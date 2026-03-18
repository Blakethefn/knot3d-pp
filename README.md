# knot3d-pp

C++ port of the knot3d workbench with a shared engine, CLI pipeline, and Qt GUI target.

## Configure

If your dependencies are already installed system-wide, the presets below work as-is.

If you are using vcpkg, set `VCPKG_ROOT` and pass the toolchain on the first configure:

```bash
export VCPKG_ROOT=/path/to/vcpkg
```

### CLI Debug

```bash
cmake --preset cli-debug \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

### CLI Release

```bash
cmake --preset cli-release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

### GUI Release

The `gui-release` preset enables the vcpkg manifest `gui` feature when vcpkg is active, so Qt/VTK dependencies are requested only for GUI builds.

```bash
cmake --preset gui-release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

## Build

```bash
cmake --build --preset build-cli-debug
```

## Test

```bash
ctest --preset test-cli-debug
```

## Install

```bash
cmake --install build/cli-release --prefix ./dist
```

## Parse The Trefoil Example

```bash
./build/cli-debug/knot3d --pd-file examples/trefoil.json --dump-json
```

## Analyze A Knot

```bash
./build/cli-debug/knot3d --pd-file examples/trefoil.json --analyze --out out/trefoil --dump-json
```

## Run The Unknotting Search

```bash
./build/cli-debug/knot3d --pd-file examples/trefoil.json --unknotting-search --out out/trefoil_u --dump-json
```

## Export Mesh Outputs

```bash
./build/cli-debug/knot3d --pd-file examples/trefoil.json --export-mesh --out out/trefoil_mesh --dump-json
```

## Normalize A Fixture

```bash
./build/cli-debug/knot3d --pd-file examples/figure_eight.json --normalize --dump-json
```

## Build Topology

```bash
./build/cli-debug/knot3d --pd-file examples/trefoil.json --topology --dump-json
```

## Launch The GUI

```bash
./build/gui-release/knot3d_gui
```

## Output Contracts

- `analysis_json` is versioned with `schema_version`.
- `unknotting_json` is versioned with `schema_version` and distinguishes `native_upper_bound` from `lookup_upper_bound_hint`.
- `crossing_changes_json` is a versioned payload with `crossing_changes`.
- Invariant payloads now include `provenance` so lookup-backed fields are explicit.
- Session files include a required `version` field and reject unsupported versions on load.

## Current Native Math Coverage

- Alexander polynomial and determinant are computed natively from a Wirtinger Alexander matrix.
- Signature is computed natively for alternating single-component diagrams via state-count formulas.
- The bundled low-crossing table is now only used as an oracle for naming and geometry hints, not as the primary classical invariant path.
- The bundled unknotting upper bound is labeled as a lookup hint when native search does not certify a candidate.

## GUI Runtime Notes

- The GUI binary builds successfully in the current environment.
- Runtime currently depends on a working Qt platform plugin. In this environment only `xcb` is available.
- A headless smoke attempt with `-platform offscreen` fails because the `offscreen` plugin is not installed.
- For reliable GUI verification, run `./build/knot3d_gui` in an environment with the required X11/Wayland Qt plugin stack available.

## Validation Checklist

```bash
cmake --build --preset build-cli-debug
ctest --preset test-cli-debug
./build/cli-debug/knot3d --pd-file examples/trefoil.json --analyze --out out/trefoil
./build/cli-debug/knot3d --pd-file examples/trefoil.json --unknotting-search --out out/trefoil_u
./build/cli-debug/knot3d --pd-file examples/trefoil.json --export-mesh --out out/trefoil_mesh
cmake --build --preset build-gui-release
./build/gui-release/knot3d_gui
```
