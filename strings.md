# Strings in void

On strings I'm not especially opinionated

I have slices and arrays which will be the foundation

```void

buffer: [100]UInt8

// string = ""
string = buffer[0:0] 
set string.* = "Write some data into the buffer"

```
