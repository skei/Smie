#ifndef smie_icons_included
#define smie_icons_included
//----------------------------------------------------------------------

/*
  the icons of the modules, for when they are shown small in the graph. only lines, so they can be drawn in any size and color.

  a drawing is a text, on a square of 24 x 24, with y downwards. each part begins with a letter:

    m x y x y ...           lines from point to point
    b x y x y x y x y       a curve: where it starts, the two points that pull at it, where it ends
    c x y r                 a circle
    d x y r                 a dot

  a module can have its own, with "icon" at the top of the file: a drawing like this, or the name of one from the list below.
  without it, it is the one with the name of the module, else the one for the group
*/

#include <algorithm>
#include <map>
#include "graph/smie_text.h"

//----------------------------------------------------------------------

struct SMIE_IconPart {
  char                kind    = 'm';
  std::vector<float>  numbers = {};
};

typedef std::vector<SMIE_IconPart> SMIE_Icon;

//----------

struct SMIE_IconText {
  const char* names;            // modules, and groups with _ instead of spaces
  const char* text;
};

inline const std::vector<SMIE_IconText>& SMIE_GetIconTexts() {
  static const std::vector<SMIE_IconText> icons = {

    // waves

    { "sine sources shape_sine phase_sine",         "b 3 12 6 1 9 1 12 12 b 12 12 15 23 18 23 21 12" },
    { "triangle shape_triangle polyblamp",          "m 3 12 7.5 4 16.5 20 21 12" },
    { "saw shape_saw polyblep",                     "m 3 18 12 6 12 18 21 6 21 18" },
    { "pulse shape_pulse",                          "m 3 17 3 7 12 7 12 17 21 17 21 7" },
    { "saws",                                       "m 3 13 9 4 9 13 15 4 15 13 m 8 20 14 11 14 20 20 11 20 20" },
    { "noise pink_noise",                           "m 3 12 5 6 7 17 9 9 11 20 13 4 15 15 17 8 19 18 21 11" },
    { "fm",                                         "b 3 12 5 1 8 1 10 12 b 10 12 11 23 12.5 23 13.5 12 b 13.5 12 14.5 1 15.5 1 16.5 12 b 16.5 12 18 23 20 23 21 12" },
    { "harmonics spectrum_tones",                   "m 4 20 4 4 m 8 20 8 9 m 12 20 12 12 m 16 20 16 15 m 20 20 20 17" },
    { "wavetable morph waterfall",                  "m 3 8 8 4 13 10 18 6 m 5 13.5 10 9.5 15 15.5 20 11.5 m 3 19 8 15 13 21 18 17" },
    { "sampler wavetable_file shape_file",          "m 4 10 4 14 m 7 7 7 17 m 10 4 10 20 m 13 8 13 16 m 16 6 16 18 m 19 10 19 14" },
    { "string",                                     "b 3 12 9 4 15 4 21 12 b 3 12 9 20 15 20 21 12" },
    { "modal",                                      "b 6 17 8 15 6 5 12 5 b 12 5 18 5 16 15 18 17 m 5 17 19 17 d 12 20 1.5 m 12 3 12 5" },
    { "terrain plasma_land picture_land surface",   "m 2 19 9 7 13 14 16 9 22 19 2 19" },
    { "padsynth paulstretch",                       "b 7 18 1 18 2 11 7 12 b 7 12 7 5 16 5 16 11 b 16 11 22 10 22 18 17 18 m 7 18 17 18" },
    { "turning_dots",                               "c 12 12 8 d 12 4 2.2 d 19 16 2.2 d 5 16 2.2" },
    { "scrub",                                      "c 12 12 9 d 12 12 2 m 12 12 18 5.5" },

    // things that make sound

    { "bow bowed_string bowed_bar string_pair",     "b 3 14 9 8 15 8 21 14 b 3 14 9 20 15 20 21 14 m 6 3 17 22" },
    { "physical flute whistle pipe clarinet saxophone brass reed jet", "m 3 11 15 11 21 6 21 18 15 13 3 13 3 11 m 7 11 7 8 m 11 11 11 8" },
    { "bottle",                                     "m 10 3 14 3 14 8 17 12 17 21 7 21 7 12 10 8 10 3" },
    { "cymbal",                                     "b 3 10 8 6 16 6 21 10 b 3 10 8 14 16 14 21 10 m 12 13 12 21 d 12 9 1.2" },
    { "skin",                                       "b 4 8 4 4 20 4 20 8 b 4 8 4 12 20 12 20 8 m 4 8 4 17 m 20 8 20 17 b 4 17 4 21 20 21 20 17" },
    { "shaker",                                     "c 12 9 6 m 12 15 12 22 d 10 8 1 d 14 10 1 d 12 6 1" },
    { "lips vocal_cords vocal_tract vowel_shape vowel vocoder voice_shape voice_size spectrum_whisper", "b 3 12 8 4 10 6 12 8 b 12 8 14 6 16 4 21 12 b 3 12 8 20 16 20 21 12 m 6 12 18 12" },

    // phase

    { "phase phasor",                               "m 3 19 12 5 12 19 21 5 21 19" },
    { "phase_bend phase_curve phase_pinch",         "m 4 4 4 20 20 20 b 4 20 14 20 19 14 20 5" },
    { "phase_mirror",                               "m 3 19 12 5 21 19" },
    { "phase_reverse",                              "m 3 19 3 5 12 19 12 5 21 19" },
    { "phase_sync",                                 "m 3 19 10 6 10 19 17 6 17 19 21 12" },
    { "phase_times phase_formant",                  "m 3 19 7 5 7 19 11 5 11 19 15 5 15 19 19 5 19 19" },
    { "phase_shift spectrum_shift",                 "m 3 12 21 12 m 15 6 21 12 15 18" },
    { "shape_window",                               "b 3 19 9 19 9 5 12 5 b 12 5 15 5 15 19 21 19" },

    // building blocks and math

    { "building_blocks integrate",                  "b 17 5 10 0 14 24 7 19" },
    { "slope",                                      "m 4 19 20 5 20 19 4 19" },
    { "smooth one_pole follower",                   "m 3 19 6 19 b 6 19 8 6 14 5 21 5" },
    { "hold smooth_jumps",                          "m 3 16 8 16 8 8 13 8 13 13 18 13 18 5 21 5" },
    { "math add",                                   "m 12 4 12 20 m 4 12 20 12" },
    { "subtract",                                   "m 4 12 20 12" },
    { "multiply",                                   "m 6 6 18 18 m 18 6 6 18" },
    { "divide",                                     "m 4 12 20 12 d 12 6 1.8 d 12 18 1.8" },
    { "absolute",                                   "m 4 4 4 20 m 20 4 20 20 m 8.5 8 15.5 16 m 15.5 8 8.5 16" },
    { "compare",                                    "m 7 5 18 12 7 19" },
    { "maximum",                                    "m 4 18 12 6 20 18 m 4 4 20 4" },
    { "minimum",                                    "m 4 6 12 18 20 6 m 4 20 20 20" },
    { "limit limiter",                              "m 3 19 8 19 16 5 21 5" },
    { "round crush wavelet_crush",                  "m 3 19 7 19 7 14 12 14 12 9 17 9 17 5 21 5" },
    { "matrix",                                     "m 4 4 20 4 20 20 4 20 4 4 m 4 12 20 12 m 12 4 12 20 d 8 8 2 d 16 16 2" },
    { "life",                                       "d 12 5 2.2 d 18 11.5 2.2 d 6 18 2.2 d 12 18 2.2 d 18 18 2.2" },
    { "bars",                                       "m 4 20 4 13 m 9.3 20 9.3 6 m 14.6 20 14.6 10 m 20 20 20 16" },
    { "overtones",                                  "m 4 20 4 4 m 8 20 8 10 m 12 20 12 13 m 16 20 16 15.5 m 20 20 20 17" },
    { "effect_order",                               "m 3 8 13 8 13 16 3 16 3 8 m 15 8 21 8 21 16 15 16 m 6 4 18 4 m 15.5 2 18 4 15.5 6" },
    { "level_gate",                                 "m 3 11 21 11 m 3 20 6 20 9 5 13 5 16 20 21 20" },
    { "in_key",                                     "m 4 5 20 5 20 19 4 19 4 5 m 9.3 12 9.3 19 m 14.7 12 14.7 19 m 7.5 5 7.5 12 11 12 11 5 m 13 5 13 12 16.5 12 16.5 5" },
    { "scale",                                      "m 7 20 7 4 m 3 8 7 4 11 8 m 17 20 17 11 m 14 14 17 11 20 14" },
    { "bend curve curve_points time_curve",         "m 4 4 4 20 20 20 b 4 20 12 20 8 6 20 6" },

    // filters

    { "filters filter ladder resonator",            "m 3 10 8 10 b 8 10 13 10 13 3 15 6 b 15 6 17 9 18 15 20 20" },
    { "notch allpass",                              "m 3 7 7 7 b 7 7 11 7 11 12 12 20 b 12 20 13 12 13 7 17 7 m 17 7 21 7" },
    { "comb tuned_delay",                           "m 4 20 4 5 m 8 20 8 11 m 12 20 12 5 m 16 20 16 11 m 20 20 20 5" },
    { "eq equalizer multi_filter",                  "b 3 12 7 12 7 5 10 5 b 10 5 13 5 13 18 16 18 b 16 18 19 18 18 12 21 12 d 10 5 1.8 d 16 18 1.8" },
    { "bands band_levels band_split band_compressor octaves", "m 3 20 3 12 8 12 8 20 m 9.5 20 9.5 5 14.5 5 14.5 20 m 16 20 16 9 21 9 21 20" },
    { "dc_blocker",                                 "m 3 20 5 20 b 5 20 7 7 9 7 12 7 m 12 7 21 7" },

    // effects

    { "effects echoes delay spectrum_echo",         "m 4 20 4 4 m 9.3 20 9.3 9 m 14.6 20 14.6 13 m 20 20 20 16.5" },
    { "delay1 buffer",                              "m 2 12 7 12 m 7 6 17 6 17 18 7 18 7 6 m 17 12 22 12" },
    { "tape",                                       "m 2 5 22 5 22 19 2 19 2 5 c 8 11 3 c 16 11 3 m 8 14 16 14" },
    { "reverb room convolution convolution_live convolution_move", "d 5 12 2.2 b 9 7 12 9 12 15 9 17 b 13 4 18 8 18 16 13 20 b 17 2 24 7 24 17 17 22" },
    { "drive shaper",                               "m 3 19 7 19 b 7 19 13 19 11 5 17 5 m 17 5 21 5" },
    { "fold",                                       "m 3 18 8 5 11 14 14 9 17 18 21 5" },
    { "compressor spectrum_contrast",               "m 3 21 12 10 21 6 m 3 3 3 21 21 21" },
    { "gate",                                       "m 3 19 9 19 9 5 21 5" },
    { "chorus phaser",                              "b 3 9 6 1 9 1 12 9 b 12 9 15 17 18 17 21 9 b 3 15 6 7 9 7 12 15 b 12 15 15 23 18 23 21 15" },
    { "pitch_shift transpose spectrum_tune",        "m 12 20 12 4 m 6 10 12 4 18 10" },
    { "stretch width spectrum_slow",                "m 3 12 21 12 m 7 8 3 12 7 16 m 17 8 21 12 17 16" },
    { "freeze",                                     "m 12 3 12 21 m 4.2 7.5 19.8 16.5 m 4.2 16.5 19.8 7.5" },
    { "grains",                                     "d 5 8 1.7 d 10 14 2.2 d 14 6 1.7 d 19 12 2.2 d 7 19 1.7 d 16 18 1.7" },
    { "denoise",                                    "m 3 12 5 6 7 17 9 9 11 12 21 12" },
    { "split_hits hits",                            "m 3 20 5 4 7 15 9 12 11 20 m 13 20 15 8 17 17 19 15 21 20" },
    { "timeline lanes",                             "m 3 6 9 6 m 13 6 21 6 m 3 12 6 12 m 10 12 16 12 m 3 18 13 18 m 17 18 21 18" },

    // spectrum

    { "spectrum to_spectrum from_spectrum",         "m 3 20 3 15 m 6.6 20 6.6 9 m 10.2 20 10.2 4 m 13.8 20 13.8 11 m 17.4 20 17.4 7 m 21 20 21 16" },
    { "spectrum_robot",                             "m 5 8 19 8 19 19 5 19 5 8 d 9.5 13 1.6 d 14.5 13 1.6 m 12 8 12 4 d 12 3.5 1.3" },
    { "spectrum_swap",                              "m 8 4 8 19 m 4 15 8 19 12 15 m 16 20 16 5 m 12 9 16 5 20 9" },
    { "spectrum_paint",                             "m 20 3 10 13 m 8 12 12 16 b 8 12 3 14 6 19 3 21 b 3 21 10 22 12 19 12 16" },

    // mixing

    { "gain volume",                                "m 5 4 5 20 20 12 5 4" },
    { "mixing mix spectrum_morph",                  "m 4 4 12 13 20 4 m 12 13 12 21" },
    { "blend",                                      "b 3 19 12 19 12 5 21 5 b 3 5 12 5 12 19 21 19" },
    { "pan",                                        "m 3 12 21 12 m 7 8 3 12 7 16 m 17 8 21 12 17 16 d 12 12 2.5" },
    { "select spectrum_pick",                       "d 5 5 2 d 5 19 2 d 19 12 2 m 5 5 19 12" },

    // modulation and tempo

    { "modulation lfo beat_lfo",                    "m 3 12 21 12 b 3 12 6 2 9 2 12 12 b 12 12 15 22 18 22 21 12" },
    { "envelope contour bent_envelope",                           "m 3 20 7 5 11 11 16 11 21 20" },
    { "random chance_filter",                       "m 4 4 20 4 20 20 4 20 4 4 d 8.5 8.5 1.6 d 15.5 15.5 1.6 d 15.5 8.5 1.6 d 8.5 15.5 1.6 d 12 12 1.6" },
    { "steps",                                      "m 3 20 3 14 8 14 8 9 13 9 13 16 18 16 18 5 21 5 21 20" },
    { "trigger",                                    "m 13 3 6 13 12 13 10 21 18 10 12 10 13 3" },
    { "tempo clock beat_time beat",                 "c 12 12 9 m 12 6 12 12 16 14" },
    { "sequencer drum_grid",                        "m 4 4 20 4 20 20 4 20 4 4 m 4 12 20 12 m 12 4 12 20 d 8 8 2 d 16 16 2" },
    { "stutter spectrum_pieces",                    "m 3 5 3 19 m 6.5 5 6.5 19 m 10 5 10 19 m 15 3 15 21 m 21 3 21 21" },

    // midi, in and out

    { "midi notes last_note note_out pitch",        "d 8 18 3.2 m 11 18 11 3 b 11 3 12 8 19 7 17 13" },
    { "arp pattern_arp",                            "d 4 19 2 d 9.3 14 2 d 14.6 9 2 d 20 4 2" },
    { "voices",                                     "c 12 7 3.5 c 6 16 3.5 c 18 16 3.5" },
    { "key_range key_up",                           "m 4 4 20 4 20 20 4 20 4 4 m 9.3 4 9.3 20 m 14.6 4 14.6 20 d 9.3 8 1.8 d 14.6 8 1.8" },
    { "touch",                                      "d 12 12 2.5 c 12 12 6 c 12 12 9.5" },
    { "in_and_out audio_in side_in",                "m 12 3 12 15 m 7 10 12 15 17 10 m 4 20 20 20" },
    { "audio_out extra_out",                        "m 3 9 7 9 12 4 12 20 7 15 3 15 3 9 b 15 8 18 10 18 14 15 16 b 18 5 23 9 23 15 18 19" },

    // to turn, and to look at

    { "controls knob dial film_knob control control_out amount", "c 12 12 9 m 12 12 17.5 5.5" },
    { "button",                                     "c 12 12 9 d 12 12 4.5" },
    { "onoff",                                      "m 12 3 12 11 b 8 6 1 10 4 20 12 20 b 12 20 20 20 23 10 16 6" },
    { "slider",                                     "m 3 12 21 12 d 14 12 3.2" },
    { "range",                                      "m 3 12 21 12 d 8 12 2.8 d 17 12 2.8" },
    { "number show_value",                          "m 9 4 7 20 m 17 4 15 20 m 4 9 20 9 m 4 15 20 15" },
    { "xy_pad",                                     "m 4 4 20 4 20 20 4 20 4 4 d 14 9 2.5" },
    { "analysis meter film_meter needle rms",       "m 3 18 21 18 b 4 15 6 4 18 4 20 15 m 12 18 16 9" },
    { "look scope",                                 "m 3 4 21 4 21 20 3 20 3 4 b 5 12 7.5 3 9.5 3 12 12 b 12 12 14.5 21 16.5 21 19 12" },
    { "chart history",                              "m 4 4 4 20 20 20 m 7 16 11 10 14 13 20 5" },
    { "picture gallery picture_tones picture_filter pictures picture_file", "m 3 5 21 5 21 19 3 19 3 5 m 3 17 9 11 13 15 16 12 21 17 c 16 8.5 1.4" },
    { "plasma picture_plasma",                                     "c 9 10 6 c 15 14 6" },
    { "picture_echo",                               "m 3 3 21 3 21 21 3 21 3 3 m 7 7 17 7 17 17 7 17 7 7 m 10.5 10.5 13.5 10.5 13.5 13.5 10.5 13.5 10.5 10.5" },
    { "picture_draw",                               "m 3 4 21 4 21 20 3 20 3 4 b 6 16 9 6 12 18 18 8" },
    { "picture_mix",                                "m 3 3 15 3 15 15 3 15 3 3 m 9 9 21 9 21 21 9 21 9 9" },
    { "picture_blur",                               "m 3 4 21 4 21 20 3 20 3 4 c 12 12 5 c 12 12 2" },
    { "picture_color",                              "c 9 9 5.5 c 15 9 5.5 c 12 15 5.5" },
    { "picture_at",                                 "m 3 4 21 4 21 20 3 20 3 4 d 14 10 2.2 m 14 4 14 7 m 14 13 14 20 m 3 10 11 10 m 17 10 21 10" },
    { "picture_follow",                             "b 2 12 7 5 17 5 22 12 b 22 12 17 19 7 19 2 12 d 12 12 3" },
    { "values values_show",                         "m 4 20 4 12 m 8 20 8 6 m 12 20 12 10 m 16 20 16 15 m 20 20 20 4" },
    { "values_at",                                  "m 4 20 4 12 m 8 20 8 10 m 16 20 16 10 m 20 20 20 13 d 12 5 2.2 m 12 9 12 20" },
    { "values_glide",                               "m 4 20 4 7 m 9 20 9 10 m 14 20 14 14 m 19 20 19 17 b 5 3 10 4 14 9 20 12" },
    { "values_turn",                                "m 6 20 6 12 m 10 20 10 9 m 14 20 14 14 m 18 20 18 11 b 5 7 9 2 15 2 19 6 m 15 6 19 6 19 2" },
    { "values_mix",                                 "m 4 20 4 12 m 8 20 8 15 m 16 20 16 15 m 20 20 20 12 m 12 4 12 12 m 8 8 16 8" },
    { "spectrum_values",                            "b 2 9 6 1 9 3 12 7 b 12 7 15 10 19 9 22 10 m 4 21 4 14 m 9 21 9 13 m 14 21 14 16 m 19 21 19 18" },
    { "to_wavelets from_wavelets",                  "m 3 4 21 4 m 3 10 21 10 m 3 16 21 16 m 3 20 21 20 m 3 4 3 20 m 21 4 21 20 m 12 4 12 16 m 7.5 4 7.5 10 m 16.5 4 16.5 10" },
    { "wavelets_loud",                              "m 3 4 21 4 m 3 10 14 10 m 3 16 18 16 m 3 20 9 20 m 3 4 3 20" },
    { "wavelets_move",                              "m 3 4 21 4 m 3 10 21 10 m 3 16 21 16 m 3 20 21 20 m 12 14 12 6 m 9 9 12 6 15 9" },
    { "wavelets_mix",                               "m 3 4 10 4 m 3 10 10 10 m 3 16 10 16 m 14 7 21 7 m 14 13 21 13 m 14 19 21 19 m 10 4 14 7 m 10 10 14 13 m 10 16 14 19" },
    { "wavelets_values",                            "m 3 3 21 3 m 3 7 21 7 m 3 11 21 11 m 5 21 5 16 m 10 21 10 14 m 15 21 15 17 m 20 21 20 15" },
    { "picture_values",                             "m 3 3 21 3 21 12 3 12 3 3 m 4 21 4 17 m 9 21 9 15 m 14 21 14 18 m 19 21 19 16" },
    { "values_picture",                             "m 3 12 21 12 21 21 3 21 3 12 m 4 9 4 5 m 9 9 9 3 m 14 9 14 6 m 19 9 19 4" },
    { "round_wave",                                 "c 12 12 9.5 b 6 12 9 4 11 4 12 12 b 12 12 13 20 15 20 18 12" },
    { "containers container",                       "m 3 3 21 3 21 21 3 21 3 3 m 8 8 16 8 16 16 8 16 8 8" },
    { "unknown",                                    "b 8 8 8 2 16 2 16 8 b 16 8 16 12 12 11 12 15 d 12 19 1.6" }
  };
  return icons;
}

//----------

// nullptr if there isn't one with that name

inline const char* SMIE_FindIconText(const std::string& AName) {
  static const std::map<std::string,const char*> found = []() {
    std::map<std::string,const char*> result;
    for (const SMIE_IconText& icon : SMIE_GetIconTexts()) {
      std::istringstream names(icon.names);
      std::string name;
      while (names >> name) result[name] = icon.text;
    }
    return result;
  }();
  std::map<std::string,const char*>::const_iterator it = found.find(AName);
  return (it == found.end()) ? nullptr : it->second;
}

//----------

// a drawing, or the name of one. returns "" if ok, else what is wrong

inline std::string SMIE_ParseIcon(const std::string& AText, SMIE_Icon* AIcon) {
  const char* known = SMIE_FindIconText(AText);
  std::istringstream words(known ? known : AText);
  std::string word;
  SMIE_Icon icon;
  while (words >> word) {
    if ((word == "m") || (word == "b") || (word == "c") || (word == "d")) { icon.push_back({ word[0], {} }); continue; }
    float number = 0.0f;
    if (icon.empty() || !SMIE_ParseFloat(word,&number)) return "there is no icon called '" + AText + "', and a drawing is letters (m, b, c, d) with numbers after them";
    if (!(number >= 0.0f) || (number > 24.0f)) return "an icon is drawn from 0 to 24, so " + word + " is outside of it";
    icon.back().numbers.push_back(number);
  }
  for (const SMIE_IconPart& part : icon) {
    size_t count = part.numbers.size();
    if ((part.kind == 'm') && ((count < 4) || (count & 1))) return "m in an icon needs x and y for two points or more";
    if ((part.kind == 'b') && (count != 8)) return "b in an icon needs x and y for four points";
    if (((part.kind == 'c') || (part.kind == 'd')) && (count != 3)) return std::string(1,part.kind) + " in an icon needs x, y and how large it is";
  }
  if (icon.empty()) return "expected: icon <name>, or a drawing";
  *AIcon = icon;
  return "";
}

//----------

// for a module without one of its own. there is always something

inline const SMIE_Icon& SMIE_GetUsualIcon(const std::string& AName, std::string AGroup) {
  static std::map<std::string,SMIE_Icon> icons;
  std::replace(AGroup.begin(),AGroup.end(),' ','_');
  const std::string name = SMIE_FindIconText(AName) ? AName : SMIE_FindIconText(AGroup) ? AGroup : "unknown";
  SMIE_Icon& icon = icons[name];
  if (icon.empty()) SMIE_ParseIcon(name,&icon);
  return icon;
}

//----------------------------------------------------------------------
#endif
