# Showduino pixel defaults

- Every uncommissioned programmable pixel line starts with `SHOWDUINO_PIXEL_DEFAULT_COUNT` (10); valid saved or explicitly commissioned counts are preserved.
- Use `protocol/showduino_pixel_defaults.h` for the common default and validation. The standalone legacy AVR Mega sketch mirrors 10 in its local macro because its Arduino build cannot resolve external repository headers. Missing, zero, or invalid stored counts fall back to 10 within the device limit.
- AUD-M29: the 10-pixel floor applies to a *missing or zero* stored count only. An explicitly commissioned count of 1..maximum (e.g. `PIXEL:COUNT:3`) is honoured as-is — the old code floored any stored value below 10 to 10, so a commissioned 3-pixel line lit 10 pixels. Do not reintroduce the floor for explicit counts.
- Initialise the default line during boot. Do not leave an uncommissioned programmable line dark solely because its count was never saved.
- Preserve explicit physical counts for fixed status indicators and fitted lamp/signage assemblies; the Audio Node GPIO5 status indicator is one pixel.
- Emergency takes priority over effects, tests, ownership changes, and blackouts. Saved show brightness must not dim emergency white.
