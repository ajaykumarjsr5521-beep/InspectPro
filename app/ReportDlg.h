#pragma once
#include <afxcmn.h>
#include <afxwin.h>
#include <vector>
#include "inspect/Inspection.h"
#include "resource.h"

// Shows yield per part and the defect Pareto, and exports them as an HTML report.
class CReportDlg : public CDialog {
public:
    CReportDlg(std::vector<inspect::PartSummary> parts, std::vector<inspect::DefectCount> defects,
               CWnd* parent = nullptr);

protected:
    BOOL OnInitDialog() override;
    afx_msg void OnExportHtml();
    DECLARE_MESSAGE_MAP()

private:
    std::vector<inspect::PartSummary> m_parts;
    std::vector<inspect::DefectCount> m_defects;
    CListCtrl m_partsList;
    CListCtrl m_defectsList;
};
