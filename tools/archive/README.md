# tools/archive

Retired or superseded scripts, kept runnable for reference (`tools/py -I tools/archive/<name>.py`). Nothing active
imports them; don't build new work on them.

| Script | Why it is here |
|---|---|
| `matchcheck.py`, `flagprofile.py`, `stackframes.py`, `x87diff.py`, `x87scan.py` | byte matching and the codegen checks around it; `"verify": "match"` is retired (`docs/verification.md`) |
| `cleancore.py` | the strict clean core (call-graph closure); retired as a metric for `tools/imagefree.py`'s clean & image-free; `--strict <Class>` is still the only list of dirty files under a class |
| `importblockers.py` | image-independence rankings; `tools/noimage.py` gates and `tools/status.py` report it now |
| `subsystem_progress.py` (`templates/`) | the progress page; `tools/dashboard.py` |
| `minimap.py` | the Hilbert code map, now a section of `tools/dashboard.py` |
| `candidates.py` | early work-picking list |
| `community_hooks.py` | located where community mods hook or patch the exe |
| `lanespend.py`, `lanefriction.py` | folded into `tools/lanecost.py --spend` / `--friction` |

`tests/` holds their tests. Scripts that read `refs/` or `local/` under their own checkout may need the main checkout.
