#include "dateUtils.hpp"

#include <stdexcept>
#include <cstdio> // Pentru sprintf_s
#include <algorithm>
#include <string>
#include <ctime>

// Compară două structuri SYSTEMTIME
// Returnează: -1 dacă a < b, 0 dacă sunt egale, 1 dacă a > b
int compareSystemTimes(const SYSTEMTIME& a, const SYSTEMTIME& b) {
    FILETIME fa, fb;
    SystemTimeToFileTime(&a, &fa);
    SystemTimeToFileTime(&b, &fb);

    if (fa.dwHighDateTime < fb.dwHighDateTime) return -1;
    if (fa.dwHighDateTime > fb.dwHighDateTime) return 1;
    if (fa.dwLowDateTime < fb.dwLowDateTime) return -1;
    if (fa.dwLowDateTime > fb.dwLowDateTime) return 1;
    return 0;
}

// Adaugă o zi la o structură SYSTEMTIME
void incrementSystemTime(SYSTEMTIME& st) {
    FILETIME ft;
    SystemTimeToFileTime(&st, &ft);

    // Un număr de 100-nanosecunde într-o zi:
    // 10,000,000 (secunde) * 60 * 60 * 24
    ULARGE_INTEGER uli;
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;

    uli.QuadPart += 864000000000ULL; // Adăugăm o zi

    ft.dwLowDateTime = uli.LowPart;
    ft.dwHighDateTime = uli.HighPart;
    FileTimeToSystemTime(&ft, &st);
}







std::string convertDateFormat(const std::string& dateStr, const std::string& inputFormat, const std::string& outputFormat) {
    if (dateStr.length() != inputFormat.length()) return dateStr;

    std::string y = "", m = "", d = "";

    // 1. Parsăm dateStr pe baza inputFormat
    // Căutăm pozițiile yyyy, mm, dd în formatul de intrare
    size_t yPos = inputFormat.find("yyyy");
    size_t mPos = inputFormat.find("mm");
    size_t dPos = inputFormat.find("dd");

    if (yPos != std::string::npos) y = dateStr.substr(yPos, 4);
    if (mPos != std::string::npos) m = dateStr.substr(mPos, 2);
    if (dPos != std::string::npos) d = dateStr.substr(dPos, 2);

    // 2. Construim output-ul pe baza outputFormat
    std::string result = outputFormat;

    // Înlocuim în string-ul de format (folosim un mic artificiu de siguranță)
    auto replaceAll = [&](std::string& str, const std::string& from, const std::string& to) {
        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::string::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
    };

    replaceAll(result, "yyyy", y);
    replaceAll(result, "mm", m);
    replaceAll(result, "dd", d);

    return result;
}



std::wstring convertDateFormatW(const std::wstring& dateStr, const std::wstring& inputFormat, const std::wstring& outputFormat) {
    if (dateStr.length() != inputFormat.length() || dateStr.empty()) return dateStr;

    std::wstring y = L"", m = L"", d = L"";

    // 1. Parsăm anul - verificăm întâi formatul lung de 4 caractere, apoi cel de 2
    size_t yLongPos = inputFormat.find(L"yyyy");
    size_t yShortPos = inputFormat.find(L"yy");

    if (yLongPos != std::wstring::npos) {
        y = dateStr.substr(yLongPos, 4);
    }
    else if (yShortPos != std::wstring::npos) {
        // Dacă e format scurt (ex: "26"), îi adăugăm prefixul "20" -> "2026"
        y = L"20" + dateStr.substr(yShortPos, 2);
    }

    // 2. Parsăm luna și ziua
    size_t mPos = inputFormat.find(L"mm");
    size_t dPos = inputFormat.find(L"dd");

    if (mPos != std::wstring::npos) m = dateStr.substr(mPos, 2);
    if (dPos != std::wstring::npos) d = dateStr.substr(dPos, 2);

    // 3. Construim output-ul înlocuind marcajele în outputFormat
    std::wstring result = outputFormat;

    auto replaceAllW = [&](std::wstring& str, const std::wstring& from, const std::wstring& to) {
        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::wstring::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
    };

    if (!y.empty()) replaceAllW(result, L"yyyy", y);
    if (!m.empty()) replaceAllW(result, L"mm", m);
    if (!d.empty()) replaceAllW(result, L"dd", d);

    return result;
}


std::wstring getYesterdayDate(const std::wstring& dateStr, const std::wstring& inputFormat, const std::wstring& outputFormat) {
    // Folosim funcția ta pentru a aduce data la un format standard intermediar: "yyyy-mm-dd"
    std::wstring standardDate = convertDateFormatW(dateStr, inputFormat, L"yyyy-mm-dd");
    if (standardDate.length() != 10) return L"";

    // Extragem anul, luna și ziua
    int year = std::stoi(standardDate.substr(0, 4));
    int month = std::stoi(standardDate.substr(5, 2));
    int day = std::stoi(standardDate.substr(8, 2));

    // Populăm structura de timp C
    std::tm timeinfo = {};
    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_mday = day - 1; // Scădem o zi direct din zi (mktime normalizează automat)

    // Normalizăm data (gestionează automat capetele de lună / an)
    std::time_t tt = std::mktime(&timeinfo);
    if (tt == -1) return L"";

    std::tm yesterday = {};
    if (localtime_s(&yesterday, &tt) != 0) return L"";

    wchar_t yBuf[10], mBuf[10], dBuf[10];
    swprintf(yBuf, 10, L"%04d", yesterday.tm_year + 1900);
    swprintf(mBuf, 10, L"%02d", yesterday.tm_mon + 1);
    swprintf(dBuf, 10, L"%02d", yesterday.tm_mday);

    std::wstring yearFull(yBuf);
    std::wstring yearShort = yearFull.substr(2, 2);

    // Construim rezultatul final folosind formatul dorit
    std::wstring result = outputFormat;

    auto replaceAllW = [](std::wstring& str, const std::wstring& from, const std::wstring& to) {
        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::wstring::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
    };

    // Ordinea contează: înlocuim yyyy înainte de yy, altfel yy s-ar potrivi și în interiorul lui yyyy!
    replaceAllW(result, L"yyyy", yearFull);
    replaceAllW(result, L"yy", yearShort);
    replaceAllW(result, L"mm", mBuf);
    replaceAllW(result, L"dd", dBuf);

    return result;
}

std::wstring getYesterdayDate(const std::wstring& outputFormat) {
    // Obținem timpul curent al sistemului
    std::time_t now = std::time(nullptr);

    // Scădem 86400 secunde (o zi întreagă)
    std::time_t yesterdayTime = now - (24 * 60 * 60);

    std::tm yesterday = {};
    if (localtime_s(&yesterday, &yesterdayTime) != 0) return L"";

    wchar_t yBuf[10], mBuf[10], dBuf[10];
    swprintf(yBuf, 10, L"%04d", yesterday.tm_year + 1900);
    swprintf(mBuf, 10, L"%02d", yesterday.tm_mon + 1);
    swprintf(dBuf, 10, L"%02d", yesterday.tm_mday);

    // Extragem și anii pe 2 cifre (ultimele 2 caractere din yBuf)
    std::wstring yearFull(yBuf);
    std::wstring yearShort = yearFull.substr(2, 2);

    std::wstring result = outputFormat;

    auto replaceAllW = [](std::wstring& str, const std::wstring& from, const std::wstring& to) {
        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::wstring::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
    };

    // Înlocuim întâi yyyy, apoi yy, mm și dd
    replaceAllW(result, L"yyyy", yearFull);
    replaceAllW(result, L"yy", yearShort);
    replaceAllW(result, L"mm", mBuf);
    replaceAllW(result, L"dd", dBuf);

    return result;
}