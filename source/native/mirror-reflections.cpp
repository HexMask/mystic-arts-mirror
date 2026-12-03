// SPDX-License-Identifier: GPL-3.0-or-later
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <core/pixelgrid.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <opengl/gltexture.h>
#include <opengl/glframebuffer.h>
#include <opengl/glvertexbuffer.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <epoxy/gl.h>
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QVector4D>
#include <QVector2D>
#include "mirror-mesh.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

class MysticMirrorReflections : public KWin::Effect
{
    Q_OBJECT
public:
    MysticMirrorReflections()
    {
        for (auto *window : KWin::effects->stackingOrder()) watch(window);
        connect(KWin::effects, &KWin::EffectsHandler::windowAdded, this, &MysticMirrorReflections::watch);
        connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, [this](KWin::EffectWindow *window) {
            if (m_window == window) clear();
            else invalidateReflection();
        });
        m_tick.setInterval(16);
        connect(&m_tick, &QTimer::timeout, this, [this] {
            if (m_releasing && m_clock.elapsed() >= 230) clear();
            else if (m_window) KWin::effects->addRepaintFull();
        });
    }
    bool isActive() const override { return !m_window.isNull(); }
    void prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *window,
                        KWin::WindowPrePaintData &data) override
    {
        // The backdrop must be painted even where the dragged window would
        // normally occlude it; we read it immediately before this window.
        if (window == m_window && mirrorEnabled()) data.setTranslucent();
        KWin::effects->prePaintWindow(view, window, data);
    }
#ifdef MIRROR_KWIN_PAINT_RETURNS_BOOL
    bool
#else
    void
#endif
    paintWindow(const KWin::RenderTarget &target, const KWin::RenderViewport &viewport,
                     KWin::EffectWindow *window, int mask, const KWin::Region &region,
                     KWin::WindowPaintData &data) override
    {
        const bool selected = window == m_window && mirrorEnabled() && KWin::effects->isOpenGLCompositing() && target.framebuffer();
        // Copy the already-painted scene below this window, never its own
        // surface. A single bounded GPU copy serves all reflection facets.
        const QRect scene = selected ? sceneBounds(window, viewport) : QRect();
        if (selected && !scene.isEmpty() && (m_refreshPending || scene != m_sceneBounds)) {
            ensureSceneTexture();
            if (m_sceneFbo && m_sceneFbo->valid()
                && m_sceneFbo->blitFromRenderTarget(target, viewport, scene, QRect(QPoint(0, 0), m_sceneTexture->size()))) {
                m_sceneBounds = scene;
                m_refreshPending = false;
            } else {
                m_sceneBounds = {};
            }
        }
#ifdef MIRROR_KWIN_PAINT_RETURNS_BOOL
        const bool painted = KWin::effects->paintWindow(target, viewport, window, mask, region, data);
        if (!painted) return false;
#else
        KWin::effects->paintWindow(target, viewport, window, mask, region, data);
#endif
        if (!selected || scene.isEmpty() || m_sceneBounds != scene) return
#ifdef MIRROR_KWIN_PAINT_RETURNS_BOOL
            painted
#endif
            ;
        const float fade = m_releasing ? std::max(0.0, 1.0 - m_clock.elapsed() / 230.0) : 1.0;
        const float fold = fade * fade * (3.0f - 2.0f * fade);
        // Use the same offscreen quad and paint transform as the scripted
        // material. Its UVs cover the expanded window, including its margins.
        const double scale = viewport.scale();
        const auto frame = KWin::snapToPixels(window->frameGeometry(), scale);
        const auto expanded = KWin::snapToPixels(window->expandedGeometry(), scale);
        const QPointF offset = (expanded.topLeft() - frame.topLeft()) * scale;
        const float w = expanded.width() * scale, h = expanded.height() * scale;
        QMatrix4x4 mvp = viewport.projectionMatrix();
        mvp.translate(std::round(window->pos().x() * scale), std::round(window->pos().y() * scale));
        mvp *= data.toMatrix(scale);
        const auto local = [&](QPointF uv) {
            return offset + QPointF(w * uv.x(), h * uv.y());
        };
        // Use the existing traced faces. A few hard mirrors against quieter
        // glass read better than raising opacity over the entire window.
        struct Facet { int face; float reflectance; };
        constexpr std::array<Facet, 9> facets{{
            {2, 0.58f}, {5, 0.42f}, {7, 0.80f},
            {14, 0.43f}, {16, 0.78f}, {23, 0.44f},
            {26, 0.70f}, {32, 0.24f}, {34, 0.55f}
        }};
        const GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);
        GLint oldSrcRgb = GL_ONE, oldDstRgb = GL_ZERO;
        GLint oldSrcAlpha = GL_ONE, oldDstAlpha = GL_ZERO;
        glGetIntegerv(GL_BLEND_SRC_RGB, &oldSrcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB, &oldDstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &oldSrcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &oldDstAlpha);
        const GLboolean scissorWasEnabled = glIsEnabled(GL_SCISSOR_TEST);
        GLint oldScissor[4];
        glGetIntegerv(GL_SCISSOR_BOX, oldScissor);
        // Project the same painted bounds for the GL clip. Do not remap the
        // vertex positions to framebuffer coordinates a second time.
        GLint glViewport[4];
        glGetIntegerv(GL_VIEWPORT, glViewport);
        QRectF clip;
        const auto toPixels = [&](QPointF point) {
            const QVector3D ndc = mvp.map(QVector3D(point));
            return QPointF(glViewport[0] + (ndc.x() + 1.0) * glViewport[2] * 0.5,
                           glViewport[1] + (ndc.y() + 1.0) * glViewport[3] * 0.5);
        };
        const std::array<QPointF, 4> bounds{{
            toPixels(local({0, 0})), toPixels(local({1, 0})),
            toPixels(local({0, 1})), toPixels(local({1, 1}))
        }};
        const auto [minX, maxX] = std::minmax_element(bounds.begin(), bounds.end(),
            [](QPointF a, QPointF b) { return a.x() < b.x(); });
        const auto [minY, maxY] = std::minmax_element(bounds.begin(), bounds.end(),
            [](QPointF a, QPointF b) { return a.y() < b.y(); });
        clip = QRectF{QPointF(minX->x(), minY->y()), QPointF(maxX->x(), maxY->y())};
        QRect scissor = clip.toAlignedRect().intersected(QRect(QPoint(0, 0), target.size()));
        if (scissorWasEnabled)
            scissor = scissor.intersected(QRect(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]));
        if (scissor.isEmpty()) return
#ifdef MIRROR_KWIN_PAINT_RETURNS_BOOL
            painted
#endif
            ;
        glEnable(GL_SCISSOR_TEST);
        glScissor(scissor.x(), scissor.y(), scissor.width(), scissor.height());
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        for (const auto &facet : facets) {
            const auto &face = MysticMirrorMesh::faces[facet.face];
            const auto projected = [&](int index) {
                const auto &v = MysticMirrorMesh::vertices[index];
                const float lift = facet.face >= 28 ? 0.08f + 0.025f * (facet.face % 3) : 0.0f;
                const float depth = (v.z - lift) * fold;
                const float perspective = 1.0f / (1.0f + depth * 0.60f);
                return QPointF(std::clamp((v.x - 0.5f) * perspective + 0.5f, 0.0f, 1.0f),
                               std::clamp((v.y - 0.5f) * perspective + 0.5f, 0.0f, 1.0f));
            };
            const QPointF uvA = projected(face[0]), uvB = projected(face[1]), uvC = projected(face[2]);
            const QPointF a = local(uvA);
            const QPointF b = local(uvB);
            const QPointF c = local(uvC);
            // Stable normals from the authored 3D mesh choose where each
            // shard looks. Translating the window moves its reflection rays'
            // origins in desktop space without changing the shard's pose.
            const auto meshPoint = [&](int i) {
                const auto &v = MysticMirrorMesh::vertices[i];
                const float aspect = w / std::max(1.0f, h);
                return QVector3D(v.x * aspect, v.y, v.z);
            };
            const QVector3D p0 = meshPoint(face[0]);
            const QVector3D p1 = meshPoint(face[1]);
            const QVector3D p2 = meshPoint(face[2]);
            QVector3D normal = QVector3D::crossProduct(p1 - p0, p2 - p0).normalized();
            if (normal.z() < 0.0f) normal = -normal;
            const QPointF center = (uvA + uvB + uvC) / 3.0;
            const QPointF origin = expanded.topLeft() + QPointF(expanded.width() * center.x(),
                                                                 expanded.height() * center.y());
            const QPointF direction(normal.x() * normal.z(), normal.y() * normal.z());
            const QPointF sampleCenter = origin + 330.0 * direction;
            const auto textureUV = [&](QPointF p) {
                // Mirror left/right and skew the footprint with the plane,
                // rather than stretching a different flat crop in each face.
                const double x = (p.x() - center.x()) * expanded.width();
                const double y = (p.y() - center.y()) * expanded.height();
                const QPointF point = sampleCenter + QPointF(-x * (0.78 + normal.z() * 0.25) + y * 0.55 * normal.x(),
                                                               y * (0.76 + normal.z() * 0.23) + x * 0.55 * normal.y());
                return QVector2D(std::clamp((point.x() - scene.x()) / scene.width(), 0.002, 0.998),
                                 1.0 - std::clamp((point.y() - scene.y()) / scene.height(), 0.002, 0.998));
            };
            const std::array<KWin::GLVertex2D, 3> vertices{{
                {{float(a.x()), float(a.y())}, textureUV(uvA)},
                {{float(b.x()), float(b.y())}, textureUV(uvB)},
                {{float(c.x()), float(c.y())}, textureUV(uvC)}
            }};
            auto *shader = KWin::ShaderManager::instance()->pushShader(KWin::ShaderTrait::MapTexture | KWin::ShaderTrait::Modulate);
            shader->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, mvp);
            shader->setUniform(KWin::GLShader::Mat4Uniform::TextureMatrix,
                               m_sceneTexture->matrix(KWin::NormalizedCoordinates));
            shader->setUniform(KWin::GLShader::Vec4Uniform::ModulationConstant, QVector4D(0.95f, 0.98f, 1.0f, facet.reflectance * fade));
            m_sceneTexture->bind();
            auto *vbo = KWin::GLVertexBuffer::streamingBuffer();
            vbo->reset();
            vbo->setVertices(vertices);
            vbo->render(GL_TRIANGLES);
            m_sceneTexture->unbind();
            KWin::ShaderManager::instance()->popShader();
        }
        glBlendFuncSeparate(oldSrcRgb, oldDstRgb, oldSrcAlpha, oldDstAlpha);
        if (!blendWasEnabled) glDisable(GL_BLEND);
        glScissor(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]);
        if (!scissorWasEnabled) glDisable(GL_SCISSOR_TEST);
#ifdef MIRROR_KWIN_PAINT_RETURNS_BOOL
        return painted;
#endif
    }
private:
    void invalidateReflection()
    {
        if (!m_window || m_releasing || m_refreshPending) return;
        m_refreshPending = true;
        KWin::effects->addRepaintFull();
    }
    void backdropChanged(KWin::EffectWindow *window, const KWin::RectF &area)
    {
        if (window == m_window || !m_window || m_releasing) return;
        if (m_sceneBounds.intersects(area.toAlignedRect())) invalidateReflection();
    }
    void watch(KWin::EffectWindow *window)
    {
        if (!window) return;
        connect(window, &KWin::EffectWindow::windowDamaged, this, [this](KWin::EffectWindow *w) {
            backdropChanged(w, w->expandedGeometry());
        });
        connect(window, &KWin::EffectWindow::windowFrameGeometryChanged, this,
                [this](KWin::EffectWindow *w, const KWin::RectF &oldGeometry) {
                    backdropChanged(w, oldGeometry);
                    backdropChanged(w, w->expandedGeometry());
                });
        connect(window, &KWin::EffectWindow::windowStartUserMovedResized, this, [this](KWin::EffectWindow *w) { begin(w); });
        connect(window, &KWin::EffectWindow::windowStepUserMovedResized, this,
                [this](KWin::EffectWindow *w, const KWin::RectF &) {
                    if (w->isUserMove()) begin(w);
                    if (m_window == w) {
                        KWin::effects->addRepaint(m_lastGeometry);
                        w->addRepaintFull();
                        if (m_lastGeometry != w->frameGeometry()) {
                            m_lastGeometry = w->frameGeometry();
                            invalidateReflection();
                        }
                    }
                });
        connect(window, &KWin::EffectWindow::windowFinishUserMovedResized, this, [this](KWin::EffectWindow *w) {
            if (m_window == w) { m_releasing = true; m_clock.restart(); m_tick.start(); w->addRepaintFull(); }
        });
    }
    static bool mirrorEnabled()
    {
        return KWin::effects->isEffectLoaded(QStringLiteral("mystic-arts-mirror-surface"));
    }
    void begin(KWin::EffectWindow *window)
    {
        if (!mirrorEnabled()) return;
        if (!window->isUserMove() || !(window->isNormalWindow() || window->isDialog())) return;
        if (m_window == window && !m_releasing) return;
        m_window = window;
        m_lastGeometry = window->frameGeometry();
        m_releasing = false;
        m_refreshPending = true;
        m_sceneBounds = {};
        m_tick.stop();
        KWin::effects->addRepaintFull();
    }
    static QRect sceneBounds(KWin::EffectWindow *window, const KWin::RenderViewport &viewport)
    {
        const QRect available = viewport.renderRect().toAlignedRect();
        // Use a window-sized neighborhood and take less than one full HD
        // read on large outputs; none of this ever leaves the GPU.
        return window->expandedGeometry().toAlignedRect().adjusted(-175, -175, 175, 175).intersected(available);
    }
    void ensureSceneTexture()
    {
        if (m_sceneTexture) return;
        m_sceneTexture = KWin::GLTexture::allocate(GL_RGBA8, QSize(512, 512));
        if (m_sceneTexture) {
            m_sceneTexture->setFilter(GL_LINEAR);
            m_sceneTexture->setWrapMode(GL_CLAMP_TO_EDGE);
            m_sceneFbo = std::make_unique<KWin::GLFramebuffer>(m_sceneTexture.get());
        }
    }
    void clear()
    {
        KWin::effects->addRepaint(m_lastGeometry);
        if (m_window) m_window->addRepaintFull();
        m_window.clear();
        m_tick.stop();
        m_releasing = false;
        m_sceneBounds = {};
    }
    QPointer<KWin::EffectWindow> m_window;
    KWin::RectF m_lastGeometry;
    std::unique_ptr<KWin::GLTexture> m_sceneTexture;
    std::unique_ptr<KWin::GLFramebuffer> m_sceneFbo;
    QTimer m_tick;
    QElapsedTimer m_clock;
    bool m_releasing = false;
    bool m_refreshPending = false;
    QRect m_sceneBounds;
};
KWIN_EFFECT_FACTORY(MysticMirrorReflections, "mirror-reflections.json")
#include "mirror-reflections.moc"
