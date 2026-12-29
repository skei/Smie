# a number. click on it to type another one

module number
group controls
in param value = 0 min -20000 max 20000 face number
out param out
block:
    out = value;
