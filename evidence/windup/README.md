# evidence/windup — §19.3 heavy minigun windup visibility (2026-12-08)

Task-20 (w9-windup). Report: `docs/reports/S19.3-WINDUP-VISIBILITY-2026-12-08.md`.

| file | content |
| --- | --- |
| `readings.txt` | every raw trace line / pixel-diff number quoted by the report |
| `shots/main_on.png`, `shots/main_off.png` | **main pair**: debug camera, `--player-weapon-attach off`, only `--gesture-layer` toggles |
| `shots/main_on_crop.png`, `shots/main_off_crop.png` | 3× nearest-neighbour crop of the character region (578,243)-(709,418) |
| `shots/default_on.png`, `shots/default_off.png` | product default (`--player-weapon-attach on`), same camera, gun in hand |
| `shots/follow_on.png`, `shots/follow_off.png` | follow-camera pair — **NOT visibility evidence**, see report §7 (camera/body intersection) |

Reproduce (verify lock is exclusive; every run goes through lockrun):

```
bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w9-windupvis -- bash /d/tmp-w9-windupvis/evidence5.sh   # main pair
bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w9-windupvis -- bash /d/tmp-w9-windupvis/evidence6.sh   # default config pair
bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w9-windupvis -- bash /d/tmp-w9-windupvis/evidence4.sh   # fx pair + follow pair
python D:/tmp-w9-windupvis/bmp-diff-report.py <off.bmp> <on.bmp> --min-delta 16 --patch 433,130,400,400
python D:/tmp-w9-windupvis/patchstats.py <off.bmp> <on.bmp> 16 433,130,400,400 0,540,200,120
```

Full BMPs and full traces (~30 MB) stay outside the repo in `D:/tmp-w9-windupvis/evidence/`.
`--capture-tick` is the playback tick: `serverTick = playbackTick + first_entities_tick` (10320 for this demo).
