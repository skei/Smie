A small voice that can say the sounds of a language, one after the other. It is a buzz, like the one in the throat, and a hiss, through five filters. The filters slide from one sound to the next and never jump, and that is what we hear as speech.

This says *hello* once a second:

```
module hello_again
group sources
uses speech
out signal out
state:
    speech_voice voice;
    float list[16];
    int count, now, left;
init:
    s.count = speech_write(s.list,16,"h a l ah uu");
sample:
    if (--s.left <= 0) {
      const int which = (s.now < s.count) ? (int)s.list[s.now] : 0;
      const int next = (s.now + 1 < s.count) ? (int)s.list[s.now + 1] : 0;
      speech_say(&s.voice,which,next);
      s.left = (int)((which ? speech_time(which) : 1.0f) * sr);
      s.now = (s.now < s.count) ? s.now + 1 : 0;
    }
    out = speech_next(&s.voice,110.0f,1.0f,0.05f,sr);
```

`speech_find("sh")` is the number of a sound, and 0 is silence. The names of all of them are in `speech_sounds`, at the top of `speech.h`. `words` is the module that uses it, with a keyboard of sounds to click on.
