# QLog logbook for MadModem

Base source is QLog 0.54.2 at commit
[eebdfd55](https://github.com/foldynl/QLog/commit/eebdfd55e23679fc641fe07694a65a8a4020b32b).
Authors, licenses and upstream data notices are included here.

MadModem starts the companion process from its background logbook queue.
The companion owns the QLog database and opens its logbook window on demand.
The local protocol carries typed QSO records. A request identifier is committed
with the QSO so a lost reply can be retried safely. A revision from the contacts
table lets MadModem refresh its worked-before index after a change in QLog.

This build uses the native LogbookWidget, filters, QSO editor, awards, ADIF
and Cabrillo tools, QSL dialogs and ON4KST chat in a dedicated Qt window.
The integrated station profiles describe the logged station location.
The SQL migrations retain the original QLog schema for QSO compatibility.

On Linux the companion builds with Qt SQL, Charts and SVG, SQLite, OpenSSL,
Zlib and QtKeychain for the selected Qt version. Use the matching packages
on the system. The Windows Credential Store implementation is derived from
QtKeychain 0.15.0 and builds with the companion on Windows. GitHub workflows
install the platform dependencies and stage the companion beside MadModem.
