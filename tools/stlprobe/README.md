# `tools/stlprobe/`

MSVC 14.40 STL probe sources and build script (`stlprobe.ps1`) used by `tools/libmatch.py` to match standard-library template instantiations in the original binary.

## Building probes
- Full build (writes to main checkout's `local/stlprobe` and updates `sources.sha256`):
  ```powershell
  tools\stlprobe\stlprobe.ps1
  ```
- Targeted build of a probe source into a scratch/lane directory (without modifying `local/stlprobe`; note `-Only probe_cleancore.cpp` builds all families in `probe_cleancore.cpp`):
  ```powershell
  tools\stlprobe\stlprobe.ps1 -Only probe_cleancore.cpp -Out <dir>
  tools\py.cmd -I tools\libmatch.py --add-objects <dir> --dry-run
  ```

## `ledger.jsonl` schema
`tools/stlprobe/ledger.jsonl` records every attempted RVA from lanes `261216r`, `261216ze`, and `261216zj` (both matched and rejected/near-miss/EA-code/collision) so future runs do not repeat dead ends. One JSON object per line, sorted by `(int(rva, 16), lane)`, with no duplicate `(rva, lane)` keys:

| Field | Type | Description |
|---|---|---|
| `rva` | string | Target RVA in lowercase hex (`"0x..."`) |
| `size` | int \| null | Original function size in bytes (if known) |
| `lane` | string | Lane ID that attempted this RVA (e.g. `"261216r"`, `"261216ze"`, `"261216zj"`) |
| `outcome` | string | One of `"matched"`, `"near-miss"`, `"ea-code"`, `"skipped-collision"` |
| `hypothesis` | string | Expected STL instantiation / function identity |
| `standin_layout` | string | Stand-in type/allocator layout used in the probe (or `"n/a"`) |
| `toolset` | string | MSVC toolset version (e.g. `"14.40"`) |
| `flags_tried` | string[] | Compiler flag combinations tried |
| `probe_source` | string | Probe source file (and `FAM` in `probe_cleancore.cpp` once folded) |
| `nearest_bytes` | int \| null | Closest compiled probe body size in bytes (if applicable) |
| `reason` | string | Outcome summary (match confirmation, byte/instruction delta, or collision/EA reason) |
| `next_hypothesis` | string | Next idea to try, or `"none"` if settled (`matched`, `ea-code`, or confirmed collision) |
