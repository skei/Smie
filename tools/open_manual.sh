#!/bin/bash

# opens the manual at a page, in the program you use for pdf files. smie does this when you click on the picture of a module
#
#   bash tools/open_manual.sh docs/smie-manual.pdf 162 module-lorenz
#
# each program has its own way to be told about the page. if yours isn't here, the manual opens where that program wants to

FILE="$1"
PAGE="$2"
PLACE="$3"              # the name of the heading, inside the pdf

# what a host has open must not be held open by the program that shows the manual

for fd in /proc/$$/fd/*; do
  fd="${fd##*/}"
  if [ "$fd" -gt 2 ] && [ "$fd" != 255 ]; then eval "exec $fd>&-"; fi
done

APP="$(xdg-mime query default application/pdf 2>/dev/null)"
APP="${APP%%;*}"
APP="${APP%.desktop}"

function start {
  command -v "$1" > /dev/null || return       # like a flatpak
  exec setsid "$@"
}

case "$APP" in
  *xreader*)                  start xreader --named-dest="$PLACE" "$FILE" ;;
  *[Ee]vince*)                start evince --named-dest="$PLACE" "$FILE" ;;
  *atril*)                    start atril --named-dest="$PLACE" "$FILE" ;;
  *[Pp]apers*)                start papers --named-dest="$PLACE" "$FILE" ;;
  *okular*)                   start okular --page "$PAGE" "$FILE" ;;
  *qpdfview*)                 start qpdfview --unique "$FILE#$PAGE" ;;
  *zathura*)                  start zathura --page="$PAGE" "$FILE" ;;
  *mupdf*)                    start mupdf "$FILE" "$PAGE" ;;
  *firefox*|*chrom*|*brave*|*vivaldi*|*microsoft-edge*|*librewolf*)
    ADDRESS="${FILE//%/%25}"; ADDRESS="${ADDRESS// /%20}"; ADDRESS="${ADDRESS//#/%23}"; ADDRESS="${ADDRESS//\?/%3F}"
    start "$APP" "file://$ADDRESS#page=$PAGE" ;;
esac
exec setsid xdg-open "$FILE"
