#include "InspectProApp.h"

#include <afxcmn.h>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "Convert.h"
#include "InspectionDlg.h"
#include "MainDlg.h"
#include "inspect/InMemoryRepository.h"
#include "inspect/OdbcRepository.h"
#include "inspect/ReportBuilder.h"

// Visual styles for common controls.
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

CInspectProApp theApp;

namespace {

const wchar_t* kDefaultConn =
    L"Driver={ODBC Driver 17 for SQL Server};Server=(localdb)\\MSSQLLocalDB;"
    L"Database=InspectPro;Trusted_Connection=yes;";

struct Options {
    bool demo = false;
    bool smoke = false;
    CString conn;
};

Options ParseCommandLine() {
    Options o;
    for (int i = 1; i < __argc; ++i) {
        CString arg = __wargv[i];
        if (arg.CompareNoCase(L"/demo") == 0) o.demo = true;
        else if (arg.CompareNoCase(L"/smoke") == 0) o.smoke = true;
        else if (arg.CompareNoCase(L"/conn") == 0 && i + 1 < __argc) o.conn = __wargv[++i];
    }
    return o;
}

// Connection string: /conn, then INSPECTPRO_CONN, then InspectPro.ini next to the exe.
CString ResolveConnection(const Options& o) {
    if (!o.conn.IsEmpty()) return o.conn;
    wchar_t* env = nullptr;
    size_t len = 0;
    if (_wdupenv_s(&env, &len, L"INSPECTPRO_CONN") == 0 && env != nullptr) {
        CString value = env;
        free(env);
        if (!value.IsEmpty()) return value;
    }
    wchar_t exePath[MAX_PATH] = {0};
    GetModuleFileName(nullptr, exePath, MAX_PATH);
    CString ini = exePath;
    ini = ini.Left(ini.ReverseFind(L'\\') + 1) + L"InspectPro.ini";
    wchar_t value[1024] = {0};
    GetPrivateProfileString(L"Database", L"ConnectionString", kDefaultConn, value, 1024, ini);
    return value;
}

void AddSampleData(inspect::IInspectionRepository& repo) {
    struct Row { const char* part; const char* lot; double nom, tol, meas; const char* defect; };
    const Row rows[] = {
        {"WH-1001", "L-2401", 25.0, 0.10, 25.04, ""},    {"WH-1001", "L-2401", 25.0, 0.10, 25.17, "DIM"},
        {"WH-1001", "L-2402", 25.0, 0.10, 24.98, ""},    {"MR-2002", "L-2402", 40.0, 0.20, 40.05, "SCR"},
        {"MR-2002", "L-2403", 40.0, 0.20, 39.71, "DIM"}, {"BR-3003", "L-2403", 12.5, 0.05, 12.52, ""},
        {"BR-3003", "L-2404", 12.5, 0.05, 12.50, "BUR"}, {"CL-4004", "L-2404", 8.0, 0.02, 8.01, ""}};
    std::vector<inspect::Inspection> batch;
    for (const auto& r : rows) {
        inspect::Inspection i;
        i.partNumber = r.part; i.lotNumber = r.lot; i.inspector = "Demo";
        i.nominal = r.nom; i.tolerance = r.tol; i.measured = r.meas; i.defectCode = r.defect;
        batch.push_back(i);
    }
    repo.addBatch(batch);
}

void Log(const char* text) {
    // A GUI app has no console; write to stdout for CI logs (redirected) and the debugger.
    std::fputs(text, stdout);
    std::fputs("\n", stdout);
    std::fflush(stdout);
    OutputDebugStringA(text);
}

#define SMOKE_CHECK(cond) do { if (!(cond)) { Log("SMOKE FAIL: " #cond); return 1; } } while (0)

// Opens the real dialogs without showing them and drives them through their code paths.
int RunSmokeTest(inspect::IInspectionRepository& repo) {
    CMainDlg main(repo, L"smoke test");
    SMOKE_CHECK(main.Create(IDD_MAIN, nullptr));
    const int before = main.LoadRows();

    // Add a failing part through the entry dialog's own validation.
    inspect::Inspection blank;
    CInspectionDlg entry(blank, true, &main);
    SMOKE_CHECK(entry.Create(IDD_INSPECTION, &main));
    entry.SetDlgItemText(IDC_PART, L" wh-9009 ");
    entry.SetDlgItemText(IDC_LOT, L"L-SMOKE");
    entry.SetDlgItemText(IDC_INSPECTOR, L"Smoke Test");
    entry.SetDlgItemText(IDC_NOMINAL, L"25");
    entry.SetDlgItemText(IDC_TOLERANCE, L"0.1");
    entry.SetDlgItemText(IDC_MEASURED, L"25.3");
    inspect::Inspection item;
    auto problems = entry.ReadControls(item);
    SMOKE_CHECK(problems.size() == 1);  // fail without a defect code is refused
    CString label;
    entry.GetDlgItemText(IDC_RESULT, label);
    SMOKE_CHECK(label.Find(L"FAIL") == 0);
    static_cast<CComboBox*>(entry.GetDlgItem(IDC_DEFECT))->SelectString(-1, L"DIM");
    problems = entry.ReadControls(item);
    SMOKE_CHECK(problems.empty());
    SMOKE_CHECK(item.partNumber == "WH-9009");
    entry.DestroyWindow();

    const int id = repo.add(item);
    SMOKE_CHECK(main.LoadRows() == before + 1);
    SMOKE_CHECK(main.Rows().front().id == id);

    // Filter: part prefix + failed only.
    main.SetDlgItemText(IDC_FILTER_PART, L"WH-90");
    static_cast<CComboBox*>(main.GetDlgItem(IDC_FILTER_RESULT))->SetCurSel(2);
    SMOKE_CHECK(main.LoadRows() == 1);

    // Reports and exports.
    wchar_t tmp[MAX_PATH] = {0};
    GetTempPath(MAX_PATH, tmp);
    CString error;
    SMOKE_CHECK(WriteTextFile(CString(tmp) + L"inspectpro-smoke.csv", inspect::inspectionsToCsv(main.Rows()), error));
    SMOKE_CHECK(WriteTextFile(CString(tmp) + L"inspectpro-smoke.html",
                              inspect::qualityReportHtml(repo.partSummary(), repo.defectPareto(), "Smoke"), error));

    repo.remove(id);
    main.SetDlgItemText(IDC_FILTER_PART, L"");
    static_cast<CComboBox*>(main.GetDlgItem(IDC_FILTER_RESULT))->SetCurSel(0);
    SMOKE_CHECK(main.LoadRows() == before);
    main.DestroyWindow();

    char line[128];
    std::snprintf(line, sizeof line, "SMOKE OK: %d rows before, add/filter/report/delete passed", before);
    Log(line);
    return 0;
}

}  // namespace

BOOL CInspectProApp::InitInstance() {
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&icc);
    CWinApp::InitInstance();

    const Options options = ParseCommandLine();
    std::unique_ptr<inspect::IInspectionRepository> repo;
    CString source;

    if (options.demo) {
        repo = std::make_unique<inspect::InMemoryRepository>();
        AddSampleData(*repo);
        source = L"demo data in memory";
    } else {
        const CString conn = ResolveConnection(options);
        try {
            repo = std::make_unique<inspect::OdbcRepository>(ToUtf8(conn));
            source = L"SQL Server";
        } catch (const std::exception& e) {
            if (options.smoke) {
                Log(e.what());
                m_exitCode = 2;
                return FALSE;
            }
            CString message;
            message.Format(L"Could not connect to SQL Server.\n\n%s\n\nOpen InspectPro with sample data instead?",
                           (LPCWSTR)FromUtf8(e.what()));
            if (AfxMessageBox(message, MB_YESNO | MB_ICONWARNING) != IDYES) return FALSE;
            repo = std::make_unique<inspect::InMemoryRepository>();
            AddSampleData(*repo);
            source = L"demo data in memory";
        }
    }

    if (options.smoke) {
        try {
            m_exitCode = RunSmokeTest(*repo);
        } catch (const std::exception& e) {
            Log(e.what());
            m_exitCode = 1;
        }
        return FALSE;
    }

    CMainDlg dlg(*repo, source);
    m_pMainWnd = &dlg;
    dlg.DoModal();
    return FALSE;  // dialog app: quit when the main dialog closes
}

int CInspectProApp::ExitInstance() {
    CWinApp::ExitInstance();
    return m_exitCode;
}
