#!/bin/sh
set -eu
case "$(uname -s)" in
    Darwin)
        destination=${PREFIX:-"$HOME/Applications"}/WingGifEditor2.app
        source=WingGifEditor2.app
        ;;
    *)
        destination=${PREFIX:-"$HOME/.local/opt"}/WingGifEditor2
        source=WingGifEditor2
        ;;
esac
if [ -e "$destination" ]; then
    printf '%s\n' "Destination already exists: $destination" >&2
    exit 1
fi
mkdir -p "$(dirname "$destination")"
cp -PR "$source" "$destination"
printf '%s\n' "Installed at $destination"
