"""Run in an isolated KWin session only. Deterministic geometric test fixture."""
import os
from pathlib import Path
from PySide6.QtCore import QTimer, Qt
from PySide6.QtWidgets import QApplication, QLabel

class DragLabel(QLabel):
    def mousePressEvent(self, event):
        if event.button() == Qt.LeftButton:
            self.windowHandle().startSystemMove()

app = QApplication([])
bg = QLabel("MIRROR BACKDROP")
bg.setWindowTitle("MIRROR-CI-BACKDROP")
bg.resize(730, 550)
bg.setAlignment(Qt.AlignCenter)
bg.setStyleSheet("font-size:32px;color:white;background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 teal,stop:.5 navy,stop:1 gold)")
bg.show()
w = DragLabel("MIRROR TEST WINDOW")
w.setWindowTitle("MIRROR-CI-TARGET")
w.setAlignment(Qt.AlignCenter)
w.setStyleSheet("font-size:27px;color:white;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #181f44,stop:.65 #665e92,stop:1 #248577)")
w.resize(400, 236)
w.show()
QTimer.singleShot(650, lambda: (Path(os.environ["XDG_RUNTIME_DIR"]) / "mirror-ready").touch())
app.exec()
