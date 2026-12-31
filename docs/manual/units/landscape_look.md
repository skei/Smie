Shows a landscape in colors, seen from the front and a little from above, with the loop on the ground, and lets you drag the loop. You give it a function that says how high the ground is somewhere, and which color it has. It is used in `picture_land` and `plasma_land`, and the last one is the shortest to copy from.

It is apart from `landscape` because it needs `gfx`, and modules without a picture should not have to bring that along. Write `uses gfx landscape landscape_look`.
