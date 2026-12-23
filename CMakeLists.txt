cmake_minimum_required(VERSION 3.20)
project(InspectPro VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)  # portable getenv in tests and tools
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ---- Core library: model, validation, SQL Server access, reports ----
add_library(inspect_core STATIC
    core/src/Validation.cpp
    core/src/InMemoryRepository.cpp
    core/src/ReportBuilder.cpp
    core/src/OdbcRepository.cpp)
target_include_directories(inspect_core PUBLIC core/include)
if(WIN32)
    target_link_libraries(inspect_core PUBLIC odbc32)
else()
    find_library(ODBC_LIB odbc REQUIRED)
    target_link_libraries(inspect_core PUBLIC ${ODBC_LIB})
endif()

# ---- Tests ----
enable_testing()
add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE inspect_core)
add_test(NAME unit_tests COMMAND unit_tests)

add_executable(sqlserver_tests tests/sqlserver_tests.cpp)
target_link_libraries(sqlserver_tests PRIVATE inspect_core)
add_test(NAME sqlserver_tests COMMAND sqlserver_tests)

# ---- Benchmark: row-by-row inserts vs one transaction ----
add_executable(bench_inserts tools/bench_inserts.cpp)
target_link_libraries(bench_inserts PRIVATE inspect_core)

# ---- MFC desktop application (Windows, Visual Studio with the MFC component) ----
if(WIN32 AND MSVC)
    set(CMAKE_MFC_FLAG 2)  # shared MFC DLL
    add_executable(InspectPro WIN32
        app/InspectProApp.cpp
        app/MainDlg.cpp
        app/InspectionDlg.cpp
        app/ReportDlg.cpp
        app/Convert.cpp
        app/InspectPro.rc)
    target_compile_definitions(InspectPro PRIVATE UNICODE _UNICODE _AFXDLL)
    target_link_libraries(InspectPro PRIVATE inspect_core)
    set_target_properties(InspectPro PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()
