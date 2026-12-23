#include "MainDlg.h"

#include <afxdlgs.h>
#include "Convert.h"
#include "InspectionDlg.h"
#include "ReportDlg.h"
#include "inspect/ReportBuilder.h"

namespace {
enum Column { ColId, ColPart, ColLot, ColNominal, ColTol, ColMeasured, ColDeviation, ColResult, ColDefect, ColInspector, ColDate };
}

BEGIN_MESSAGE_MAP(CMainDlg, CDialog)
    ON_BN_CLICKED(IDC_REFRESH, &CMainDlg::OnSearch)
    ON_BN_CLICKED(IDC_ADD, &CMainDlg::OnAdd)
    ON_BN_CLICKED(IDC_EDIT_ROW, &CMainDlg::OnEdit)
    ON_BN_CLICKED(IDC_DELETE, &CMainDlg::OnDelete)
    ON_BN_CLICKED(IDC_REPORT, &CMainDlg::OnReport)
    ON_BN_CLICKED(IDC_EXPORT, &CMainDlg::OnExportCsv)
    ON_CBN_SELCHANGE(IDC_FILTER_RESULT, &CMainDlg::OnSearch)
    ON_NOTIFY(NM_DBLCLK, IDC_LIST, &CMainDlg::OnListDoubleClick)
    ON_NOTIFY(NM_CUSTOMDRAW, IDC_LIST, &CMainDlg::OnListCustomDraw)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_LIST, &CMainDlg::OnListSelectionChanged)
END_MESSAGE_MAP()

CMainDlg::CMainDlg(inspect::IInspectionRepository& repo, const CString& sourceLabel, CWnd* parent)
    : CDialog(IDD_MAIN, parent), m_repo(repo), m_sourceLabel(sourceLabel) {}

BOOL CMainDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    m_list.SubclassDlgItem(IDC_LIST, this);
    m_resultFilter.SubclassDlgItem(IDC_FILTER_RESULT, this);
    static_cast<CEdit*>(GetDlgItem(IDC_FILTER_PART))->LimitText(20);

    m_resultFilter.AddString(L"All");
    m_resultFilter.AddString(L"Passed");
    m_resultFilter.AddString(L"Failed");
    m_resultFilter.SetCurSel(0);

    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    struct { const wchar_t* title; int fmt; int width; } cols[] = {
        {L"Id", LVCFMT_RIGHT, 45},        {L"Part", LVCFMT_LEFT, 80},
        {L"Lot", LVCFMT_LEFT, 70},        {L"Nominal", LVCFMT_RIGHT, 65},
        {L"Tol \x00B1", LVCFMT_RIGHT, 50}, {L"Measured", LVCFMT_RIGHT, 70},
        {L"Deviation", LVCFMT_RIGHT, 70}, {L"Result", LVCFMT_CENTER, 50},
        {L"Defect", LVCFMT_CENTER, 50},   {L"Inspector", LVCFMT_LEFT, 100},
        {L"Inspected at", LVCFMT_LEFT, 120}};
    for (int i = 0; i < (int)(sizeof cols / sizeof cols[0]); ++i)
        m_list.InsertColumn(i, cols[i].title, cols[i].fmt, cols[i].width);

    LoadRows();
    return TRUE;
}

int CMainDlg::LoadRows() {
    CString part;
    GetDlgItemText(IDC_FILTER_PART, part);
    part.Trim();
    part.MakeUpper();
    inspect::InspectionFilter filter;
    filter.partPrefix = ToUtf8(part);
    filter.result = static_cast<inspect::ResultFilter>(m_resultFilter.GetCurSel() < 0 ? 0 : m_resultFilter.GetCurSel());

    try {
        m_rows = m_repo.find(filter);
    } catch (const std::exception& e) {
        m_rows.clear();
        ShowError(L"Loading inspections", e);
    }

    m_list.SetRedraw(FALSE);
    m_list.DeleteAllItems();
    CString cell;
    int failed = 0;
    for (int i = 0; i < (int)m_rows.size(); ++i) {
        const auto& r = m_rows[i];
        cell.Format(L"%d", r.id);
        m_list.InsertItem(i, cell);
        m_list.SetItemData(i, (DWORD_PTR)i);
        m_list.SetItemText(i, ColPart, FromUtf8(r.partNumber));
        m_list.SetItemText(i, ColLot, FromUtf8(r.lotNumber));
        m_list.SetItemText(i, ColNominal, FormatFixed(r.nominal, 3));
        m_list.SetItemText(i, ColTol, FormatFixed(r.tolerance, 3));
        m_list.SetItemText(i, ColMeasured, FormatFixed(r.measured, 3));
        cell.Format(L"%+.3f", r.deviation());
        m_list.SetItemText(i, ColDeviation, cell);
        m_list.SetItemText(i, ColResult, r.passed() ? L"PASS" : L"FAIL");
        m_list.SetItemText(i, ColDefect, FromUtf8(r.defectCode));
        m_list.SetItemText(i, ColInspector, FromUtf8(r.inspector));
        m_list.SetItemText(i, ColDate, FromUtf8(r.inspectedAt));
        if (!r.passed()) ++failed;
    }
    m_list.SetRedraw(TRUE);
    m_list.Invalidate();

    CString status;
    status.Format(L"%d inspections shown, %d failed.   Data source: %s", (int)m_rows.size(), failed,
                  (LPCWSTR)m_sourceLabel);
    SetStatus(status);
    UpdateButtons();
    return (int)m_rows.size();
}

void CMainDlg::OnOK() { LoadRows(); }
void CMainDlg::OnSearch() { LoadRows(); }

int CMainDlg::SelectedIndex() const {
    POSITION pos = m_list.GetFirstSelectedItemPosition();
    return pos ? m_list.GetNextSelectedItem(pos) : -1;
}

void CMainDlg::UpdateButtons() {
    const BOOL hasSelection = SelectedIndex() >= 0;
    GetDlgItem(IDC_EDIT_ROW)->EnableWindow(hasSelection);
    GetDlgItem(IDC_DELETE)->EnableWindow(hasSelection);
    GetDlgItem(IDC_EXPORT)->EnableWindow(!m_rows.empty());
}

void CMainDlg::SetStatus(const CString& text) { SetDlgItemText(IDC_STATUS, text); }

void CMainDlg::ShowError(const CString& action, const std::exception& e) {
    CString message;
    message.Format(L"%s failed.\n\n%s", (LPCWSTR)action, (LPCWSTR)FromUtf8(e.what()));
    AfxMessageBox(message, MB_ICONERROR);
}

void CMainDlg::OnAdd() {
    inspect::Inspection blank;
    if (!m_rows.empty()) {  // carry over the last part, lot and inspector to speed up entry
        blank.partNumber = m_rows.front().partNumber;
        blank.lotNumber = m_rows.front().lotNumber;
        blank.inspector = m_rows.front().inspector;
    }
    CInspectionDlg dlg(blank, true, this);
    if (dlg.DoModal() != IDOK) return;
    try {
        const int id = m_repo.add(dlg.Result());
        LoadRows();
        CString s;
        s.Format(L"Saved inspection %d.", id);
        SetStatus(s);
    } catch (const std::exception& e) {
        ShowError(L"Saving the inspection", e);
    }
}

void CMainDlg::OnEdit() {
    const int index = SelectedIndex();
    if (index < 0) return;
    CInspectionDlg dlg(m_rows[index], false, this);
    if (dlg.DoModal() != IDOK) return;
    try {
        m_repo.update(dlg.Result());
        LoadRows();
    } catch (const std::exception& e) {
        ShowError(L"Updating the inspection", e);
    }
}

void CMainDlg::OnDelete() {
    const int index = SelectedIndex();
    if (index < 0) return;
    CString question;
    question.Format(L"Delete inspection %d of part %s?", m_rows[index].id,
                    (LPCWSTR)FromUtf8(m_rows[index].partNumber));
    if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    try {
        m_repo.remove(m_rows[index].id);
        LoadRows();
    } catch (const std::exception& e) {
        ShowError(L"Deleting the inspection", e);
    }
}

void CMainDlg::OnReport() {
    try {
        CReportDlg dlg(m_repo.partSummary(), m_repo.defectPareto(), this);
        dlg.DoModal();
    } catch (const std::exception& e) {
        ShowError(L"Building the quality report", e);
    }
}

void CMainDlg::OnExportCsv() {
    CFileDialog dlg(FALSE, L"csv", L"inspections.csv", OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST,
                    L"CSV files (*.csv)|*.csv||", this);
    if (dlg.DoModal() != IDOK) return;
    CString error;
    if (!WriteTextFile(dlg.GetPathName(), inspect::inspectionsToCsv(m_rows), error))
        AfxMessageBox(error, MB_ICONERROR);
    else
        SetStatus(L"Exported " + dlg.GetPathName());
}

void CMainDlg::OnListDoubleClick(NMHDR*, LRESULT* result) {
    OnEdit();
    *result = 0;
}

void CMainDlg::OnListSelectionChanged(NMHDR*, LRESULT* result) {
    UpdateButtons();
    *result = 0;
}

// Draws failed inspections in red so they stand out.
void CMainDlg::OnListCustomDraw(NMHDR* hdr, LRESULT* result) {
    auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(hdr);
    *result = CDRF_DODEFAULT;
    switch (draw->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            *result = CDRF_NOTIFYITEMDRAW;
            break;
        case CDDS_ITEMPREPAINT: {
            const size_t row = (size_t)draw->nmcd.lItemlParam;
            if (row < m_rows.size() && !m_rows[row].passed()) draw->clrText = RGB(176, 0, 32);
            break;
        }
        default:
            break;
    }
}
