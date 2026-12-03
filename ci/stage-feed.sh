#!/usr/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Only the protected signing job calls this with a dedicated signing subkey.
set -euo pipefail
umask 077
files=(dist/*.rpm)
[[ ${#files[@]} == 1 && -f ${files[0]} ]]
[[ $(rpm -qp --qf '%{NAME}:%{ARCH}' "${files[0]}") == mystic-arts-mirror-native:x86_64 ]]
[[ $(rpm -qpl "${files[0]}" | grep -Ec '^/usr/lib64/mystic-mirror/[0-9a-f]{64}/[0-9a-f]{64}/kwin/effects/plugins/libmystic_mirror_reflections.so$') == 1 ]]
(cd dist; sha256sum --strict -c SHA256SUMS)
: "${MIRROR_SIGNING_SUBKEY:?The dedicated signing subkey is missing}"
export GNUPGHOME=$(mktemp -d)
trap 'gpgconf --kill all 2>/dev/null || :; rm -rf "$GNUPGHOME"' EXIT
gpg --batch --import RPM-GPG-KEY-mystic-arts
printf '%s\n' "$MIRROR_SIGNING_SUBKEY" | gpg --batch --import
unset MIRROR_SIGNING_SUBKEY
expected=$(gpg --batch --show-keys --with-colons RPM-GPG-KEY-mystic-arts | awk -F: '$1=="fpr" && !printed {print $10;printed=1}')
[[ "$expected" =~ ^[A-F0-9]{40}$ ]]
secret=$(gpg --batch --with-colons --list-secret-keys | awk -F: '$1=="fpr" && !printed {print $10;printed=1}')
test "$expected" = "$secret"

target=site/fedora/44/x86_64
mkdir -p "$target"
cp "${files[0]}" "$target/"
rpmfile="$target/$(basename "${files[0]}")"
rpmsign --addsign --define '_openpgp_sign gpg' --define "_openpgp_sign_id $expected" --define "_gpg_name $expected" "$rpmfile"
mkdir -p "$GNUPGHOME/rpmdb"
rpmkeys --dbpath "$GNUPGHOME/rpmdb" --import RPM-GPG-KEY-mystic-arts
rpmkeys --dbpath "$GNUPGHOME/rpmdb" --checksig --verbose "$rpmfile" | tee "$GNUPGHOME/rpm-check"
grep -Eiq 'signature.*: OK' "$GNUPGHOME/rpm-check"
createrepo_c "$target"
gpg --batch --yes --local-user "$expected" --armor --detach-sign "$target/repodata/repomd.xml"
gpg --batch --verify "$target/repodata/repomd.xml.asc" "$target/repodata/repomd.xml"
cp RPM-GPG-KEY-mystic-arts site/
cp dist/corresponding-source.tar.gz dist/build-inputs.txt site/
cat > site/mystic-arts-mirror.repo <<'REPO'
[mystic-arts-mirror]
name=Mystic Arts Mirror native companion
baseurl=https://hexmask.github.io/mystic-arts-mirror/fedora/44/x86_64/
enabled=1
gpgcheck=1
repo_gpgcheck=1
gpgkey=https://hexmask.github.io/mystic-arts-mirror/RPM-GPG-KEY-mystic-arts
REPO
printf '%s\n' '<!doctype html><title>Mystic Arts Mirror native companion</title><h1>Mystic Arts Mirror native companion</h1><p>Fedora KDE 44 x86-64 Wayland. Optional live reflection layer only, not the Collection.</p><ul><li><a href="mystic-arts-mirror.repo">DNF repository</a></li><li><a href="RPM-GPG-KEY-mystic-arts">Public signing key</a></li><li><a href="corresponding-source.tar.gz">Corresponding source</a></li></ul>' > site/index.html
chmod -R a+rX site
