#include "Convert.h"

#include <cstdio>
#include <cwchar>

CString FromUtf8(const std::string& text) {
    if (text.empty()) return CString();
    const int len = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    CString out;
    LPWSTR buf = out.GetBuffer(len);
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), buf, len);
    out.ReleaseBuffer(len);
    return out;
}

std::string ToUtf8(const CString& text) {
    if (text.IsEmpty()) return std::string();
    const int len = WideCharToMultiByte(CP_UTF8, 0, text, text.GetLength(), nullptr, 0, nullptr, nullptr);
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, text.GetLength(), &out[0], len, nullptr, nullptr);
    return out;
}

bool ParseDouble(const CString& text, double& value) {
    CString t = text;
    t.Trim();
    if (t.IsEmpty()) return false;
    wchar_t* end = nullptr;
    const double v = wcstod(t, &end);
    if (end == nullptr || *end != L'\0') return false;
    value = v;
    return true;
}

CString FormatFixed(double value, int decimals) {
    CString s;
    s.Format(L"%.*f", decimals, value);
    return s;
}

bool WriteTextFile(const CString& path, const std::string& text, CString& error) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") != 0 || f == nullptr) {
        error.Format(L"Could not open %s for writing.", (LPCWSTR)path);
        return false;
    }
    const size_t written = fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    if (written != text.size()) {
        error.Format(L"Could not write all of %s.", (LPCWSTR)path);
        return false;
    }
    return true;
}
