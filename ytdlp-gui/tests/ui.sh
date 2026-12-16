#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
temp=$(mktemp -d /tmp/vidya-ui.XXXXXX)
trap 'rm -rf "$temp"' EXIT
$CC $CFLAGS tests/ui.c "$@" -o "$temp/test" $LDFLAGS
ln -s "$PWD/fonts" "$temp/fonts"
cat > "$temp/yt-dlp" <<'MOCK'
#!/bin/sh
case "$*" in
    *"--audio-format mp3"*) exit 0;;
    *) sleep 5;;
esac
MOCK
chmod +x "$temp/yt-dlp"
"$temp/test"
