#!/bin/sh
# Adds Hearth & Levy to the applications menu of this account. Run it again after moving the folder.
# With --remove it takes the entry away.
set -e
here=$(dirname "$(readlink -f "$0")")
entry="${XDG_DATA_HOME:-$HOME/.local/share}/applications/hearth-and-levy.desktop"
if [ "$1" = --remove ]; then
  rm -f "$entry"
  echo "Hearth & Levy is no longer in the menu."
  exit
fi
case $here in *[\"\`\$\\%]*)
  echo "Please move the game to a folder without \" \` \$ \\ or % in its name first." >&2
  exit 1 ;;
esac
mkdir -p "$(dirname "$entry")"
cat > "$entry" <<END
[Desktop Entry]
Type=Application
Name=Hearth & Levy
Comment=A medieval real-time strategy game where every soldier has a home
Exec="$here/HearthAndLevy"
Icon=$here/art/crest.png
Categories=Game;StrategyGame;
StartupWMClass=HearthAndLevy
END
echo "Hearth & Levy is in the menu now."
