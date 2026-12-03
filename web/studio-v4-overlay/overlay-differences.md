# Studio overlay convergence

Audit C07: the website is the canonical source for the SHDO model, package, deploy compiler, pixel authoring, firmware limits, audio checks and pixel constants. Do not reintroduce overrides of these modules. The embedded build must include all seven. The embedding script records the exact website commit and remaining overlay paths.

**Merge dependency:** website PR [#100](https://github.com/sumkindafreak/showduino.com/pull/100) must land and pass CI before this branch merges. It brings the embedded ambience routing, time-aware allocation and strict hostname validation into the canonical website, retaining website audio and ESTOP pixel support. Otherwise removing the overlays would regress those capabilities.

Remaining UI, API, offline and authoring overlays require individual diff and offline browser verification. Their retention is temporary, not a claim of parity. The firmware team owns review before the February 2027 release. Regenerate from current website main after both merges and verify the reported source commit, then bench-test the reflashed S3. Do not treat a generated bundle as evidence of a successful flash.
