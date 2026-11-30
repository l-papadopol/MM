# QLog components in MadModem

Source: [QLog at eebdfd55e23679fc641fe07694a65a8a4020b32b](https://github.com/foldynl/QLog/tree/eebdfd55e23679fc641fe07694a65a8a4020b32b).

QLog is distributed under GPL-3.0-or-later. Copyright (C) 2020 Thomas Gatzweiler
and (C) 2021–2026 Ladislav Foldyna. See COPYING.

- `QSOFilterDateRange` comes from `core/QSOFilterDateRange.*`. The upstream
  debug hooks are removed. UTC boundary calculations and date tokens are retained.
- `QLogSmartSearchBox` adapts `ui/component/SmartSearchBox.*`. It keeps the
  searchable popup, proxy model and keyboard navigation, and takes values
  derived from the active MadModem ADIF logbook.
