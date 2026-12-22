# SQLite 3.55.0

The unmodified amalgamation (`sqlite3.c`, `sqlite3.h`) from
<https://www.sqlite.org/download.html>. SQLite is in the public domain.

It is compiled into `libsable_engine.so` with its symbols hidden
(`engine/port/sable_engine.map`), because the phone loads its own, much older
`libsqlite3.so` into the same process through Qt.
