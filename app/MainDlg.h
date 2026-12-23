#pragma once
#include <afxcmn.h>
#include <afxwin.h>
#include <vector>
#include "inspect/Repository.h"
#include "resource.h"

// Main window: searchable list of inspections with add, edit, delete,
// CSV export and the quality report. Failed parts are shown in red.
class CMainDlg : public CDialog {
public:
    CMainDlg(inspect::IInspectionRepository& repo, const CString& sourceLabel, CWnd* parent = nullptr);

    // Reloads the list from the repository using the current filter. Returns rows shown.
    int LoadRows();
    int RowCount() const { return (int)m_rows.size(); }
    const std::vector<inspect::Inspection>& Rows() const { return m_rows; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;  // Enter runs the search instead of closing
    afx_msg void OnSearch();
    afx_msg void OnAdd();
    afx_msg void OnEdit();
    afx_msg void OnDelete();
    afx_msg void OnReport();
    afx_msg void OnExportCsv();
    afx_msg void OnListDoubleClick(NMHDR* hdr, LRESULT* result);
    afx_msg void OnListCustomDraw(NMHDR* hdr, LRESULT* result);
    afx_msg void OnListSelectionChanged(NMHDR* hdr, LRESULT* result);
    DECLARE_MESSAGE_MAP()

private:
    int SelectedIndex() const;
    void UpdateButtons();
    void SetStatus(const CString& text);
    void ShowError(const CString& action, const std::exception& e);

    inspect::IInspectionRepository& m_repo;
    CString m_sourceLabel;
    std::vector<inspect::Inspection> m_rows;
    CListCtrl m_list;
    CComboBox m_resultFilter;
};
