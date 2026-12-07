# Tekken Force input-search probe

This is a **project-owned experimental tool**, separate from LibSaturn's generic
`probe`. It reads live Force state to choose ordinary Saturn pad inputs and can
record those inputs as a `.pad` timeline. It never writes guest game state.

- `probe_main.cpp`: the headless Ymir front end and its small Force-option glue.
- `force_bot.inc`: all Tekken Force memory layouts, state readers and input policies.
- `extra.cmake`: adds `force_probe` to the existing LibSaturn/Ymir build through
  `LIBSATURN_HARNESS_EXTRA_CMAKE`; no second SDK or Ymir tree is created.

Build both the generic and project-specific probes:

```sh
scripts/build_force_probe.sh
# override the dependency location if needed:
LIBSATURN_DIR=/path/to/lib-saturn scripts/build_force_probe.sh
```

The executable is `$LIBSATURN_DIR/harness/build-macos/force_probe` by default.
Its Force-specific arguments are `--pad-bot force`, `--pad-bot-match ADDRESS`,
`--pad-bot-record PATH` and `--pad-bot-log PATH`.

A bot recording is only a route-search artifact. Acceptance evidence is a new
run using `--pad-script` **without** `--pad-bot`, so the game receives only the
recorded ordinary controller inputs.

The probe front end derives from LibSaturn's GPL-3.0 harness; see
`lib-saturn/harness/LICENSE` and `lib-saturn/harness/README.md`.
