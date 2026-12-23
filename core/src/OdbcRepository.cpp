#include "inspect/OdbcRepository.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <sql.h>
#include <sqlext.h>

#include <deque>
#include <string>
#include <vector>

namespace inspect {

namespace {

std::string diagnostics(SQLSMALLINT type, SQLHANDLE handle) {
    std::string out;
    SQLCHAR state[6] = {0};
    SQLCHAR text[1024] = {0};
    SQLINTEGER native = 0;
    SQLSMALLINT len = 0;
    for (SQLSMALLINT i = 1;
         SQLGetDiagRec(type, handle, i, state, &native, text, sizeof text, &len) == SQL_SUCCESS; ++i) {
        if (!out.empty()) out += " | ";
        out += reinterpret_cast<char*>(state);
        out += ": ";
        out += reinterpret_cast<char*>(text);
    }
    return out.empty() ? "unknown ODBC error" : out;
}

void check(SQLRETURN rc, SQLSMALLINT type, SQLHANDLE handle, const char* what) {
    if (rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO || rc == SQL_NO_DATA) return;
    throw DatabaseError(std::string(what) + " failed: " + diagnostics(type, handle));
}

// Owns one statement handle.
class Statement {
public:
    explicit Statement(SQLHDBC dbc) {
        check(SQLAllocHandle(SQL_HANDLE_STMT, dbc, &h_), SQL_HANDLE_DBC, dbc, "Allocating a statement");
    }
    ~Statement() { if (h_) SQLFreeHandle(SQL_HANDLE_STMT, h_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    SQLHSTMT handle() const { return h_; }

    void prepare(const char* sql) {
        check(SQLPrepare(h_, (SQLCHAR*)sql, SQL_NTS), SQL_HANDLE_STMT, h_, "Preparing statement");
    }
    void execute(const char* what) { check(SQLExecute(h_), SQL_HANDLE_STMT, h_, what); }
    void execDirect(const char* sql, const char* what) {
        check(SQLExecDirect(h_, (SQLCHAR*)sql, SQL_NTS), SQL_HANDLE_STMT, h_, what);
    }
    bool fetch() {
        SQLRETURN rc = SQLFetch(h_);
        if (rc == SQL_NO_DATA) return false;
        check(rc, SQL_HANDLE_STMT, h_, "Fetching a row");
        return true;
    }
    void closeCursor() { SQLFreeStmt(h_, SQL_CLOSE); }
    void resetParams() {
        SQLFreeStmt(h_, SQL_RESET_PARAMS);
        strings_.clear(); lengths_.clear(); doubles_.clear(); ints_.clear();
        next_ = 0;
    }

    // Binders keep their buffers in deques so the addresses stay valid until execute.
    void bindString(const std::string& value, SQLULEN columnSize, bool nullWhenEmpty = false) {
        strings_.push_back(value);
        lengths_.push_back(nullWhenEmpty && value.empty() ? SQL_NULL_DATA : (SQLLEN)value.size());
        auto& s = strings_.back();
        check(SQLBindParameter(h_, ++next_, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, columnSize, 0,
                               (SQLPOINTER)s.c_str(), (SQLLEN)s.size() + 1, &lengths_.back()),
              SQL_HANDLE_STMT, h_, "Binding a text parameter");
    }
    void bindDecimal(double value) {
        doubles_.push_back(value);
        lengths_.push_back(0);
        check(SQLBindParameter(h_, ++next_, SQL_PARAM_INPUT, SQL_C_DOUBLE, SQL_DECIMAL, 10, 3,
                               &doubles_.back(), 0, &lengths_.back()),
              SQL_HANDLE_STMT, h_, "Binding a number parameter");
    }
    void bindInt(int value) {
        ints_.push_back(value);
        lengths_.push_back(0);
        check(SQLBindParameter(h_, ++next_, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0,
                               &ints_.back(), 0, &lengths_.back()),
              SQL_HANDLE_STMT, h_, "Binding an integer parameter");
    }

    std::string getString(SQLUSMALLINT col) {
        char buf[512];
        SQLLEN ind = 0;
        check(SQLGetData(h_, col, SQL_C_CHAR, buf, sizeof buf, &ind), SQL_HANDLE_STMT, h_, "Reading text");
        if (ind == SQL_NULL_DATA) return std::string();
        std::string s(buf);
        // Fixed-width CHAR columns come back padded with spaces.
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }
    double getDouble(SQLUSMALLINT col) {
        double v = 0; SQLLEN ind = 0;
        check(SQLGetData(h_, col, SQL_C_DOUBLE, &v, 0, &ind), SQL_HANDLE_STMT, h_, "Reading a number");
        return ind == SQL_NULL_DATA ? 0.0 : v;
    }
    int getInt(SQLUSMALLINT col) {
        SQLINTEGER v = 0; SQLLEN ind = 0;
        check(SQLGetData(h_, col, SQL_C_SLONG, &v, 0, &ind), SQL_HANDLE_STMT, h_, "Reading an integer");
        return ind == SQL_NULL_DATA ? 0 : (int)v;
    }

private:
    SQLHSTMT h_ = nullptr;
    SQLUSMALLINT next_ = 0;
    std::deque<std::string> strings_;
    std::deque<SQLLEN> lengths_;
    std::deque<double> doubles_;
    std::deque<SQLINTEGER> ints_;
};

void bindInspection(Statement& st, const Inspection& i) {
    st.bindString(i.partNumber, 20);
    st.bindString(i.lotNumber, 30);
    st.bindString(i.inspector, 50);
    st.bindDecimal(i.nominal);
    st.bindDecimal(i.tolerance);
    st.bindDecimal(i.measured);
    st.bindString(i.defectCode, 3, true);
    st.bindString(i.remarks, 200, true);
}

const char* kAdd = "{CALL dbo.usp_AddInspection(?, ?, ?, ?, ?, ?, ?, ?)}";

}  // namespace

OdbcRepository::OdbcRepository(const std::string& connectionString) {
    SQLHENV env = nullptr;
    SQLHDBC dbc = nullptr;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env)))
        throw DatabaseError("Could not allocate the ODBC environment.");
    env_ = env;
    try {
        check(SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0),
              SQL_HANDLE_ENV, env, "Setting the ODBC version");
        check(SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc), SQL_HANDLE_ENV, env, "Allocating a connection");
        dbc_ = dbc;
        SQLSetConnectAttr(dbc, SQL_ATTR_LOGIN_TIMEOUT, (SQLPOINTER)15, 0);
        check(SQLDriverConnect(dbc, nullptr, (SQLCHAR*)connectionString.c_str(), SQL_NTS,
                               nullptr, 0, nullptr, SQL_DRIVER_NOPROMPT),
              SQL_HANDLE_DBC, dbc, "Connecting to SQL Server");
    } catch (...) {
        if (dbc) SQLFreeHandle(SQL_HANDLE_DBC, dbc);
        SQLFreeHandle(SQL_HANDLE_ENV, env);
        env_ = dbc_ = nullptr;
        throw;
    }
}

OdbcRepository::~OdbcRepository() {
    if (dbc_) {
        SQLDisconnect((SQLHDBC)dbc_);
        SQLFreeHandle(SQL_HANDLE_DBC, (SQLHDBC)dbc_);
    }
    if (env_) SQLFreeHandle(SQL_HANDLE_ENV, (SQLHENV)env_);
}

int OdbcRepository::add(const Inspection& item) {
    Statement st((SQLHDBC)dbc_);
    st.prepare(kAdd);
    bindInspection(st, item);
    st.execute("Adding an inspection");
    int id = 0;
    if (st.fetch()) id = st.getInt(1);
    st.closeCursor();
    if (id <= 0) throw DatabaseError("Adding an inspection returned no id.");
    return id;
}

void OdbcRepository::update(const Inspection& item) {
    Statement st((SQLHDBC)dbc_);
    st.prepare("{CALL dbo.usp_UpdateInspection(?, ?, ?, ?, ?, ?, ?, ?, ?)}");
    st.bindInt(item.id);
    bindInspection(st, item);
    st.execute("Updating an inspection");
}

void OdbcRepository::remove(int id) {
    Statement st((SQLHDBC)dbc_);
    st.prepare("{CALL dbo.usp_DeleteInspection(?)}");
    st.bindInt(id);
    st.execute("Deleting an inspection");
}

std::vector<Inspection> OdbcRepository::find(const InspectionFilter& filter) {
    Statement st((SQLHDBC)dbc_);
    st.prepare("{CALL dbo.usp_FindInspections(?, ?)}");
    st.bindString(filter.partPrefix, 20);
    st.bindInt(static_cast<int>(filter.result));
    st.execute("Searching inspections");
    std::vector<Inspection> rows;
    while (st.fetch()) {
        Inspection r;
        r.id = st.getInt(1);
        r.partNumber = st.getString(2);
        r.lotNumber = st.getString(3);
        r.inspector = st.getString(4);
        r.nominal = st.getDouble(5);
        r.tolerance = st.getDouble(6);
        r.measured = st.getDouble(7);
        r.defectCode = st.getString(8);
        r.remarks = st.getString(9);
        r.inspectedAt = st.getString(10);
        rows.push_back(r);
    }
    return rows;
}

std::vector<PartSummary> OdbcRepository::partSummary() {
    Statement st((SQLHDBC)dbc_);
    st.execDirect("{CALL dbo.usp_PartSummary}", "Building the part summary");
    std::vector<PartSummary> out;
    while (st.fetch()) {
        PartSummary s;
        s.partNumber = st.getString(1);
        s.total = st.getInt(2);
        s.failed = st.getInt(3);
        out.push_back(s);
    }
    return out;
}

std::vector<DefectCount> OdbcRepository::defectPareto() {
    Statement st((SQLHDBC)dbc_);
    st.execDirect("{CALL dbo.usp_DefectPareto}", "Building the defect Pareto");
    std::vector<DefectCount> out;
    while (st.fetch()) out.push_back({st.getString(1), st.getInt(2)});
    return out;
}

int OdbcRepository::addBatch(const std::vector<Inspection>& items) {
    SQLHDBC dbc = (SQLHDBC)dbc_;
    check(SQLSetConnectAttr(dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0),
          SQL_HANDLE_DBC, dbc, "Starting a transaction");
    int count = 0;
    try {
        Statement st(dbc);
        st.prepare(kAdd);  // prepared once, executed per row
        for (const auto& item : items) {
            st.resetParams();
            bindInspection(st, item);
            st.execute("Adding an inspection in a batch");
            st.closeCursor();
            ++count;
        }
        check(SQLEndTran(SQL_HANDLE_DBC, dbc, SQL_COMMIT), SQL_HANDLE_DBC, dbc, "Committing");
    } catch (...) {
        SQLEndTran(SQL_HANDLE_DBC, dbc, SQL_ROLLBACK);
        SQLSetConnectAttr(dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_ON, 0);
        throw;
    }
    SQLSetConnectAttr(dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_ON, 0);
    return count;
}

void OdbcRepository::clearAll() {
    Statement st((SQLHDBC)dbc_);
    st.execDirect("DELETE FROM dbo.Inspection", "Clearing inspections");
}

}  // namespace inspect
