# where the tongue and the lips are, for vocal_tract: 0 a, 1 e, 2 i, 3 o, 4 u, and what is between them

module vowel_shape
group physical
in param vowel = 0 min 0 max 4
in param move = 0 min -4 max 4                              # added to it. connect an lfo or an envelope
in param clear = 1                                          # less is lazy. at 0 all of them are the same
out param tongue
out param height
out param lips
include:
static const float vowel_shapes[5][3] = { { 0.0f, 0.6f, 0.9f }, { 0.75f, 0.4f, 1.0f }, { 0.9f, 0.62f, 0.6f }, { 0.2f, 0.65f, 0.33f }, { 0.5f, 0.65f, 0.26f } };
block:
    float v = fminf(fmaxf(vowel + move,0.0f),3.9999f);
    int one = (int)v;
    float part = v - (float)one;
    float shape[3];
    for (int i=0; i<3; i++) shape[i] = vowel_shapes[one][i] + part * (vowel_shapes[one + 1][i] - vowel_shapes[one][i]);
    tongue = 0.4f + clear * (shape[0] - 0.4f);
    height = 0.15f + clear * (shape[1] - 0.15f);
    lips = 0.6f + clear * (shape[2] - 0.6f);
