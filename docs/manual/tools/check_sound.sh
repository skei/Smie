#!/bin/bash
# plays the graphs in examples/setups/ for three seconds each, and says how loud they are, so nothing in the manual is silent or far too loud.
# bash docs/manual/tools/check_sound.sh [graphs]

cd "$(dirname "$0")/../../.."
export TEMP_DIR=$(mktemp -d)
one() {
  graph="$1"; name=$(basename "$graph" .graph); dir="$TEMP_DIR/$name"
  build/smie-cli export "$graph" --target c --out "$dir" > "$dir.log" 2>&1 || { echo "$name EXPORT FAILED"; cat "$dir.log"; return; }
  p=$(basename "$(grep -l "_process(" "$dir"/*.h | head -1)" .h)
  cat > "$dir/main.c" <<C
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "$p.h"
#define SR 48000
#define N 256
int main(void) {
  static float in[4][N], out[16][N];
  const float* ins[4] = { in[0], in[1], in[2], in[3] };
  float* outs[16];
  float peak = 0.0f; double sum = 0.0; int bad = 0;
  $p* self = ($p*)malloc(${p}_size());
  for (int i=0; i<16; i++) outs[i] = out[i];
  ${p}_init(self,SR);
#ifdef HAS_NOTES
  ${p}_note_on(self,1,0,57,0.8f);
#endif
  for (int b=0; b<3*SR/N; b++) {
#ifdef HAS_NOTES
    if (b == 3*SR/N*2/3) ${p}_note_off(self,1,0,57);
#endif
    for (int i=0; i<N; i++) {
      double t = (double)(b * N + i) / SR, beat = fmod(t,0.5);
      float x = 0.7f * (float)(sin(6.2831853 * (50.0 * beat + 4.0 * (1.0 - exp(-beat * 30.0)))) * exp(-beat * 9.0));
      x += 0.2f * (float)(2.0 * fmod(t * 220.0,1.0) - 1.0) * (float)exp(-fmod(t,0.25) * 6.0);
      in[0][i] = in[1][i] = x;
      in[2][i] = in[3][i] = (float)(2.0 * fmod(t * 130.0,1.0) - 1.0) * 0.3f;
    }
    ${p}_process(self,ins,outs,N);
    for (int c=0; c<2; c++) for (int i=0; i<N; i++) { float x = out[c][i]; if (!isfinite(x)) bad = 1; if (fabsf(x) > peak) peak = fabsf(x); sum += x * x; }
  }
  double rms = sqrt(sum / (6.0 * SR));
  printf("%-18s peak %5.2f  rms %6.1f dB%s\n","$name",peak,20.0 * log10(rms + 1e-9),bad ? "  BROKEN" : (rms < 0.003) ? "  silent" : (peak > 1.3f) ? "  loud" : "");
  return 0;
}
C
  flags=""; grep -q "_note_on(" "$dir/$p.h" && flags="-DHAS_NOTES"
  gcc -O1 -w $flags "$dir/main.c" "$dir"/setup*.c -o "$dir/a.out" -lm 2> "$dir/err" || { echo "$name GCC FAILED"; head -5 "$dir/err"; return; }
  timeout 60 "$dir/a.out" || echo "$name CRASHED"
  rm -rf "$dir"
}
export -f one
if [ $# = 0 ]; then set -- examples/setups/*.graph; fi
printf '%s\0' "$@" | xargs -0 -P 4 -I{} bash -c 'one {}'
rm -rf "$TEMP_DIR"
