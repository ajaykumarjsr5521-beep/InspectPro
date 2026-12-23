# InspectPro

A Windows desktop application in **VC++ / MFC** for recording dimensional inspections of manufactured parts, stored in **Microsoft SQL Server**, with a quality report (yield by part and defect Pareto) that exports to HTML and CSV.

An inspector enters a part, lot, nominal size, tolerance and measured value. The app shows PASS or FAIL as the number is typed, refuses records that don't make sense, and saves them through stored procedures. Failed parts show in red, the list can be filtered by part number and result, and the quality report shows which parts and defects to look at first.

```
 MFC dialogs (Visual Studio 2022)          core library (portable C++17)            SQL Server
 ┌──────────────────────────────┐   uses   ┌───────────────────────────────┐  ODBC   ┌──────────────────────┐
 │ CMainDlg     list + filters  │ ───────► │ Inspection, validate()        │ ──────► │ dbo.Inspection       │
 │ CInspectionDlg add / edit    │          │ IInspectionRepository         │         │  PERSISTED Passed col│
 │ CReportDlg   yield + Pareto  │          │  ├ OdbcRepository (SQL Server)│         │  CHECK + FOREIGN KEY │
 └──────────────────────────────┘          │  └ InMemoryRepository (demo)  │         │ 6 stored procedures  │
                                           │ ReportBuilder (CSV, HTML)     │         └──────────────────────┘
                                           └───────────────────────────────┘
```

## Features

- **MFC desktop UI**: dialog-based app with `CListCtrl` report view (custom draw for failed rows), add/edit dialog with live PASS/FAIL and deviation, delete with confirmation, search by part-number prefix and result, CSV export, quality report dialog with HTML export.
- **SQL Server back end**: table with `CHECK` constraints, a foreign key to the defect-code list, a `PERSISTED` computed `Passed` column and a covering index; all reads and writes go through stored procedures (`usp_AddInspection`, `usp_UpdateInspection`, `usp_DeleteInspection`, `usp_FindInspections`, `usp_PartSummary`, `usp_DefectPareto`).
- **Safe data access**: ODBC with bound parameters only, LIKE wildcards in user input escaped in the procedure, `THROW` on missing rows, batch loading in one transaction with rollback on any error.
- **Same rules in C++ and SQL**: the pass rule lives in `Inspection::passed()` and in the computed column; the integration tests check that both give the same answer, including values exactly on the tolerance limit.
- **Testable design**: the UI only knows `IInspectionRepository`, so the same contract tests run against the in-memory repository and against SQL Server.

## Build (Windows)

Needs Visual Studio 2022 with **Desktop development with C++** and the **C++ MFC for latest build tools** component, plus SQL Server (Express, Developer or LocalDB) and the Microsoft ODBC Driver 17 or 18 for SQL Server.

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Or open the folder in Visual Studio (File > Open > Folder) and pick the `InspectPro.exe` target.

## Database

```bat
sqllocaldb start MSSQLLocalDB
sqlcmd -S "(localdb)\MSSQLLocalDB" -Q "CREATE DATABASE InspectPro"
sqlcmd -S "(localdb)\MSSQLLocalDB" -d InspectPro -i sql\schema.sql
```

The app takes its connection string from `/conn "<string>"`, then the `INSPECTPRO_CONN` environment variable, then `InspectPro.ini` next to the exe (see `InspectPro.ini.example`).

## Run

```bat
build\Release\InspectPro.exe            :: SQL Server
build\Release\InspectPro.exe /demo      :: sample data in memory, no database needed
```

## Tests

| Suite | What it checks |
|---|---|
| `unit_tests` | pass rule at the tolerance limit, part-number normalisation, validation, CSV and HTML escaping, report maths, in-memory repository contract |
| `sqlserver_tests` | the same repository contract on SQL Server through the stored procedures, LIKE escaping, constraints, batch rollback, connection errors |
| `InspectPro.exe /smoke` | opens the real MFC dialogs hidden, enters a record through the entry dialog, filters, builds both reports, deletes, and exits 0 on success |
| `bench_inserts` | time to load rows one by one vs. in one transaction with a prepared statement |

Results of `bench_inserts 2000` on the GitHub Actions Windows runner (SQL Server 2019 LocalDB, ODBC Driver 17), two runs:

| Load 2,000 inspections | Run 1 | Run 2 |
|---|---|---|
| one call per row, each committed on its own | 4,337 ms | 3,899 ms |
| one transaction, statement prepared once (`addBatch`) | 256 ms | 295 ms |
| filtered search + part summary on the 2,000 rows | 13 ms | 13 ms |

GitHub Actions builds everything with Visual Studio 2022 on Windows, starts SQL Server LocalDB, applies the schema and runs all four; a Linux job builds the core library with GCC and runs the unit tests.

```bat
build\Release\unit_tests.exe
set INSPECTPRO_CONN=Driver={ODBC Driver 17 for SQL Server};Server=(localdb)\MSSQLLocalDB;Database=InspectPro;Trusted_Connection=yes;
build\Release\sqlserver_tests.exe
build\Release\bench_inserts.exe 2000
```

## Project layout

```
app/          MFC application: dialogs, resources (InspectPro.rc), UTF-8 <-> CString helpers
core/         portable C++17 library: model, validation, repositories, report builder
sql/          SQL Server schema and stored procedures
tests/        unit tests, SQL Server integration tests, shared repository contract
tools/        insert benchmark
```

## License

MIT
