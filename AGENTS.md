# Project workflow

## Publishing changes

The owner wants every completed project update committed and pushed to
`origin/main`, including small fixes and documentation changes. Do this
automatically after checking the changes and running relevant tests. Use a
descriptive commit message and keep unrelated user changes intact. If the
remote has advanced or a push fails, report the problem and resolve it without
force-pushing or rewriting published history.

Keep credentials, local configuration, generated builds and binaries out of
commits. Review the staged files before publishing. Firmware flashing requires
an explicit request from the owner.

## Release records

Update the README or relevant feature documentation when behavior changes.
Record releases in [CHANGELOG.md](CHANGELOG.md), including verification and
any limits. Preserve the existing release timeline and identify reconstructed
snapshots honestly. For a new numbered release, update
`firmware-esphub/version.txt` and create a matching annotated Git tag after
verification.

## Checks

Run the relevant dashboard tests with
`node --test tools/test_focus_dashboard.cjs tools/test_pixel_dashboard.cjs`.
Build the PlatformIO and EspHub projects when firmware changes. See
[README.md](README.md) for build instructions and
[docs/POCKET_TOOLS.md](docs/POCKET_TOOLS.md) for physical checks.
