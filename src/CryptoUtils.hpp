#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <vector>

#pragma comment(lib, "crypt32.lib")

class CryptoUtils {
private:
    // Helper Base64 Encode
    static std::wstring Base64Encode(const BYTE* data, DWORD len) {
        DWORD dwNeeded = 0;
        CryptBinaryToStringW(data, len, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, NULL, &dwNeeded);
        std::vector<wchar_t> buffer(dwNeeded);
        CryptBinaryToStringW(data, len, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, buffer.data(), &dwNeeded);
        return std::wstring(buffer.data());
    }

    // Helper Base64 Decode
    static std::vector<BYTE> Base64Decode(const std::wstring& str) {
        DWORD dwNeeded = 0;
        CryptStringToBinaryW(str.c_str(), 0, CRYPT_STRING_BASE64, NULL, &dwNeeded, NULL, NULL);
        std::vector<BYTE> buffer(dwNeeded);
        CryptStringToBinaryW(str.c_str(), 0, CRYPT_STRING_BASE64, buffer.data(), &dwNeeded, NULL, NULL);
        return buffer;
    }

public:

    // Criptează un text și returnează un string Base64 (ex: "ENC:aF83a2x...")
    static std::wstring EncryptString(const std::wstring& plainText) {
        if (plainText.empty()) return L"";

        DATA_BLOB dataIn;
        DATA_BLOB dataOut;

        dataIn.pbData = (BYTE*)plainText.c_str();
        dataIn.cbData = (DWORD)((plainText.length() + 1) * sizeof(wchar_t));

        if (CryptProtectData(&dataIn, L"ANC_Config_Data", NULL, NULL, NULL, 0, &dataOut)) {
            std::wstring encryptedBase64 = Base64Encode(dataOut.pbData, dataOut.cbData);
            LocalFree(dataOut.pbData);
            return L"ENC:" + encryptedBase64; // Prefix pentru a recunoaște valorile criptate
        }
        return plainText;
    }

    // Decriptează un text criptat cu EncryptString
    static std::wstring DecryptString(const std::wstring& cipherText) {
        if (cipherText.rfind(L"ENC:", 0) != 0) {
            // Dacă nu începe cu "ENC:", înseamnă că e încă text clar (neprotejat)
            return cipherText;
        }

        std::wstring rawBase64 = cipherText.substr(4);
        std::vector<BYTE> cipherData = Base64Decode(rawBase64);
        if (cipherData.empty()) return L"";

        DATA_BLOB dataIn;
        DATA_BLOB dataOut;

        dataIn.pbData = cipherData.data();
        dataIn.cbData = (DWORD)cipherData.size();

        if (CryptUnprotectData(&dataIn, NULL, NULL, NULL, NULL, 0, &dataOut)) {
            std::wstring result((wchar_t*)dataOut.pbData);
            LocalFree(dataOut.pbData);
            return result;
        }

        return L""; // Eșec decriptare
    }
};