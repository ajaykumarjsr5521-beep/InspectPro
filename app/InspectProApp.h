#pragma once
#include <afxwin.h>

// Command line:
//   InspectPro.exe                      connect with InspectPro.ini or INSPECTPRO_CONN
//   InspectPro.exe /conn "<odbc string>" connect with the given ODBC connection string
//   InspectPro.exe /demo                 run on sample data kept in memory
//   InspectPro.exe /smoke [/demo]        open the UI hidden, exercise it, exit 0 on success
class CInspectProApp : public CWinApp {
public:
    BOOL InitInstance() override;
    int ExitInstance() override;

private:
    int m_exitCode = 0;
};
