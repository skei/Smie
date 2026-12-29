# how long some beats take, in seconds. connect it to the time of a delay. 0.75 is a dotted eighth

module beat_time
group tempo
in param beats = 0.75 min 0.03125 max 16 face number
out param time            # in seconds
out param tempo           # beats per minute
block:
    time = beats * 60.0f / song_tempo;
    tempo = song_tempo;
