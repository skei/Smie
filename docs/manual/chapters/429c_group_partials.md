# Partials

{^Partials}{^Additive synthesis}

A partial is one sine in a sound. A tone has many: the lowest is the note, and the others are its overtones. The lilac wires carry a list of them, up to 512, and each has its own pitch and loudness. `partials` makes the list, `partials_sound` plays it, and the others change it on the way, in any order.

It looks like a spectrum, but it is another thing. A spectrum is taken from a sound and is always a little late. Partials are made for each note, at once, and each of them can be moved anywhere and still be a clean tone. With `partials_follow` the two meet.

!modules partials
