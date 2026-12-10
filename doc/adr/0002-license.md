# 0002 — Project license

- **Status:** Accepted
- **Date:** 2026-12-10
- **Deciders:** @sameerkrdev

## Context

Daylayer is meant to stay fully open source and free. Candidate licenses were GPL-3.0-or-later, MPL-2.0 and Apache-2.0 (see [10-security-governance](../10-security-governance.md)). Likely dependencies include Qt 6 (LGPL-3.0/GPL, some modules GPL-only), FFmpeg (LGPL or GPL depending on build) and Exiv2/Poppler (GPL-family).

## Options

- **GPL-3.0-or-later:** modified versions that are distributed must publish their source. Compatible with Qt's LGPL/GPL modules and GPL-family libraries.
- **MPL-2.0:** file-level copyleft; easier to embed in closed products.
- **Apache-2.0:** permissive with a patent grant; forks may be closed.

## Decision

GPL-3.0-or-later for all Daylayer source, scripts and build files. Contributions are accepted under the same license with a DCO sign-off; no CLA.

## Consequences

- Every source file carries `SPDX-License-Identifier: GPL-3.0-or-later`.
- Dependencies must be GPL-3.0-compatible. Apache-2.0 code is compatible with GPLv3; GPL-2.0-only code is not.
- Fonts, icons and AI models keep their own licenses and are listed separately in the notices.
- Relicensing later would need agreement from every contributor.
