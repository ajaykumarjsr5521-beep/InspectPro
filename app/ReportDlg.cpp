#include "ReportDlg.h"

#include <afxdlgs.h>
#include "Convert.h"
#include "inspect/ReportBuilder.h"

BEGIN_MESSAGE_MAP(CReportDlg, CDialog)
    ON_BN_CLICKED(IDC_EXPORT_HTML, &CReportDlg::OnExportHtml)
END_MESSAGE_MAP()

CReportDlg::CReportDlg(std::vector<inspect::PartSummary> parts, std::vector<inspect::DefectCount> defects,
                       CWnd* parent)
    : CDialog(IDD_REPORT, parent), m_parts(std::move(parts)), m_defects(std::move(defects)) {}

BOOL CReportDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    m_partsList.SubclassDlgItem(IDC_PARTS_LIST, this);
    m_defectsList.SubclassDlgItem(IDC_DEFECTS_LIST, this);
    m_partsList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_defectsList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    m_partsList.InsertColumn(0, L"Part", LVCFMT_LEFT, 150);
    m_partsList.InsertColumn(1, L"Total", LVCFMT_RIGHT, 100);
    m_partsList.InsertColumn(2, L"Passed", LVCFMT_RIGHT, 100);
    m_partsList.InsertColumn(3, L"Failed", LVCFMT_RIGHT, 100);
    m_partsList.InsertColumn(4, L"Yield %", LVCFMT_RIGHT, 100);
    m_defectsList.InsertColumn(0, L"Defect code", LVCFMT_LEFT, 150);
    m_defectsList.InsertColumn(1, L"Count", LVCFMT_RIGHT, 100);

    int total = 0, failed = 0;
    CString cell;
    for (int i = 0; i < (int)m_parts.size(); ++i) {
        const auto& p = m_parts[i];
        total += p.total;
        failed += p.failed;
        m_partsList.InsertItem(i, FromUtf8(p.partNumber));
        cell.Format(L"%d", p.total);   m_partsList.SetItemText(i, 1, cell);
        cell.Format(L"%d", p.passed()); m_partsList.SetItemText(i, 2, cell);
        cell.Format(L"%d", p.failed);  m_partsList.SetItemText(i, 3, cell);
        m_partsList.SetItemText(i, 4, FormatFixed(p.yieldPercent(), 1));
    }
    for (int i = 0; i < (int)m_defects.size(); ++i) {
        m_defectsList.InsertItem(i, FromUtf8(m_defects[i].defectCode));
        cell.Format(L"%d", m_defects[i].count);
        m_defectsList.SetItemText(i, 1, cell);
    }
    const double yield = total == 0 ? 0.0 : 100.0 * (total - failed) / total;
    cell.Format(L"Inspections: %d    Failed: %d    Overall yield: %.1f%%", total, failed, yield);
    SetDlgItemText(IDC_TOTALS, cell);
    return TRUE;
}

void CReportDlg::OnExportHtml() {
    CFileDialog dlg(FALSE, L"html", L"quality-report.html", OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST,
                    L"HTML files (*.html)|*.html||", this);
    if (dlg.DoModal() != IDOK) return;
    CString error;
    if (!WriteTextFile(dlg.GetPathName(), inspect::qualityReportHtml(m_parts, m_defects, "Quality report"), error))
        AfxMessageBox(error, MB_ICONERROR);
    else
        ShellExecute(m_hWnd, L"open", dlg.GetPathName(), nullptr, nullptr, SW_SHOWNORMAL);
}
