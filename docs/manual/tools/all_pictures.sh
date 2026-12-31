#!/bin/bash
# pictures of all the setups, or only the ones with these names: bash docs/manual/tools/all_pictures.sh [compressor gate ...]

cd "$(dirname "$0")/.."
names="$@"                      # MISSING=1: only the ones that have no picture
[ -z "$names" ] && names=$(basename -s .graph ../../examples/setups/*.graph)
rm -rf /tmp/smie_picture_lists; mkdir -p /tmp/smie_picture_lists pictures/modules
i=0
for n in $names; do
  [ -n "$MISSING" ] && [ -f "pictures/modules/$n.png" ] && continue
  key=57; frames=45
  case $n in key_range) key=36;; scope) key=48;; esac
  grep -q "^gfx:" ../../modules/$n.mod 2>/dev/null && frames=120
  echo "../../examples/setups/$n.graph:$key:$frames:light" >> /tmp/smie_picture_lists/$((i++ % 3))
done
for list in /tmp/smie_picture_lists/*; do python3 tools/make_pictures.py pictures/modules $(cat $list) | grep -v "Warning\|Errors from\|XF86" & sleep 1; done
wait
