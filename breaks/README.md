# Break sample library

This directory preserves the project's source break recordings and their metadata. All paths in `breaks.txt` are relative to this folder. The catalog records tempo, source-bar range and a short display name; it is reference metadata, not a build-time bank.

## classics/

Ten four-bar recordings sourced from commercial records. The listed BPM values are estimated from their audio lengths. The recordings remain subject to their respective rights holders; do not redistribute or use them publicly without the required permissions.

| Name | Recording | BPM |
|---|---|---:|
| AMEN | The Winstons — Amen, Brother | 141.82 |
| DRUMMER | James Brown — Funky Drummer | 99.81 |
| THE WORM | Jimmy McGriff — The Worm | 109.79 |
| THINK | Lyn Collins — Think (About It) | 113.78 |
| COLD SWEAT | James Brown — Cold Sweat | 114.00 |
| HOT PANTS | Bobby Byrd — Hot Pants | 114.78 |
| APACHE | Incredible Bongo Band — Apache | 114.78 |
| SPORT | Lightnin' Rod — Sport | 120.69 |
| LIFE COULD | Rotary Connection — Life Could | 99.81 |
| NEW DAY | Skull Snaps — It's a New Day | 94.81 |

## cw/ and huge/

Sixty Amen loops by Dmitriy "Cyberworm" Vasilyev (rhythm-lab.com). The accompanying `huge/info.txt` states that the samples are offered royalty-free. The WAVs are 16-bit, 44.1 kHz.

## Using samples in BOY

The native BOY sample browser currently loads mono/stereo 16-bit PCM WAV files from `r36/samples/`. Copy the WAVs you are entitled to use into that folder. This library is kept as source material; BOY does not compile it into a fixed engine bank or depend on this directory at runtime.
