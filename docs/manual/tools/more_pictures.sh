#!/bin/bash
# pictures of the examples (front and graph) and of the recipes: bash docs/manual/tools/more_pictures.sh [front] [graph] [recipes]
# ONLY="pad echo" takes only those

cd "$(dirname "$0")/.."
mkdir -p pictures/examples pictures/recipes
lists() {     # files, theme, frames
  rm -rf /tmp/smie_more_lists; mkdir -p /tmp/smie_more_lists; i=0
  for f in $1; do
    n=$(basename "$f" .graph)
    [ -n "$ONLY" ] && [[ " $ONLY " != *" $n "* ]] && continue
    echo "$f:57:$3:$2" >> /tmp/smie_more_lists/$((i++ % 3))
  done
}
take() { for list in /tmp/smie_more_lists/*; do python3 tools/make_pictures.py "$1" $(cat $list) | grep -v "Warning\|Errors from\|XF86" & sleep 1; done; wait; }
for what in ${@:-front graph recipes}; do
  case $what in
    front)   lists "$(ls ../../examples/{instruments,effects,other}/*.graph)" dark 100;  PANEL=front ENDING=_front take pictures/examples;;
    graph)   lists "$(ls ../../examples/{instruments,effects,other}/*.graph)" light 60; ENDING=_graph take pictures/examples;;
    recipes) lists "$(ls ../../examples/recipes/*.graph)" light 60;          take pictures/recipes;;
  esac
done
