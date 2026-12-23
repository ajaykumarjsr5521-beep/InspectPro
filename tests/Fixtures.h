#pragma once
#include "inspect/Inspection.h"

inline inspect::Inspection makeInspection(const char* part, double nominal, double tol, double measured,
                                          const char* defect = "", const char* lot = "LOT-01") {
    inspect::Inspection i;
    i.partNumber = part;
    i.lotNumber = lot;
    i.inspector = "A. Mahto";
    i.nominal = nominal;
    i.tolerance = tol;
    i.measured = measured;
    i.defectCode = defect;
    return i;
}
