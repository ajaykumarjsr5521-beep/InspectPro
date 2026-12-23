#pragma once
#include <afxwin.h>
#include <string>

// Conversions between the UTF-8 strings of the core library and MFC's CString.
CString FromUtf8(const std::string& text);
std::string ToUtf8(const CString& text);

// Parses a number typed by the user. Returns false for empty or invalid text.
bool ParseDouble(const CString& text, double& value);

// "25.050"
CString FormatFixed(double value, int decimals);

// Writes UTF-8 text to a file. Returns false and fills error on failure.
bool WriteTextFile(const CString& path, const std::string& text, CString& error);
