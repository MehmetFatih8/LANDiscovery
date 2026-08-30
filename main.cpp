#include "ffunctions.h"
#include <iostream>
#include <locale>
#include <asio.hpp>
#include <thread>
#include <windows.h>
#include <fstream>
#include <shellapi.h>
#include <netfw.h>

//Güvenlik duvarı kontrolü için
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")


std::atomic<bool> calismali_miyim{true};
std::atomic<int> aktif_thread_sayisi{0};
static std::atomic<bool> threadtemizligi{false};
static asio::io_context io;
static lankesfi lan(io);

#ifdef _WIN32
static BOOL WINAPI ConsoleHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_CLOSE_EVENT || ctrlType == CTRL_C_EVENT || ctrlType == CTRL_SHUTDOWN_EVENT) {


        calismali_miyim = false;
        lan.socketikapat();

        // (Sayı 0 olana kadar veya maksimum 2 saniye bekle)
        const auto baslangic = std::chrono::steady_clock::now();

        while (aktif_thread_sayisi.load() > 0) {

            auto simdi = std::chrono::steady_clock::now();
            auto gecen_sure = std::chrono::duration_cast<std::chrono::milliseconds>(simdi - baslangic).count();

            if (gecen_sure >= 4000) {

                log_yaz(std::format("[KAPANIS HATA] Donguden cikiliyor! Gecen Gercek Sure: {} ms | Kalan Thread: {}",
                           gecen_sure,
                           aktif_thread_sayisi.load()));
                break;

            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));

        }


        threadtemizligi = true;

        // İşletim sisteminin anında öldürmesini engelle, temiz çıkış yapılmasına izin ver
        return TRUE;
    }
    return FALSE;
}
#endif

static void setTerminalTitle(const wchar_t* title) {
#ifdef _WIN32
    // Konsol çıktısını UTF-8 yapar
    SetConsoleOutputCP(65001);
    // Geniş karakter (wchar_t) desteği ile Türkçe başlığı ayarlar
    SetConsoleTitleW(title);
#else
    // Linux / macOS terminal başlığını değiştiren ANSI kodu
    std::cout << "\033]0;" << title << "\007";
#endif
}


void log_yaz(const std::string& mesaj){

    std::ofstream logdosyasi("log.txt", std::ios::app);
    if (logdosyasi.is_open()) {

        logdosyasi << mesaj << std::endl;
        logdosyasi.close();

    }

}


static std::string GuvenlikDuvariKontrolNative() {
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool comInitialized = SUCCEEDED(hrCom);

    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(
        __uuidof(NetFwPolicy2),
        nullptr,
        CLSCTX_INPROC_SERVER,
        __uuidof(INetFwPolicy2),
        reinterpret_cast<void **>(&pNetFwPolicy2)
    );

    if (FAILED(hr)) {
        if (comInitialized) CoUninitialize();
        return "bilinmiyor";
    }


    // Bizim EXE'nin tam yolunu al ve doğrudan küçük harfe çevir
    wchar_t exeBuffer[MAX_PATH];
    GetModuleFileNameW(nullptr, exeBuffer, MAX_PATH);
    std::wstring myExePath = exeBuffer;
    std::ranges::transform(myExePath, myExePath.begin(), ::tolower);

    INetFwRules* pRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        if (comInitialized) CoUninitialize();
        return "bilinmiyor";
    }

    IUnknown* pEnumerator = nullptr;
    pRules->get__NewEnum(&pEnumerator);

    IEnumVARIANT* pVariant = nullptr;
    if (pEnumerator) {
        pEnumerator->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void **>(&pVariant));
    }

    bool hasAllow = false;
    bool hasBlock = false;
    bool ruleFound = false;

    if (pVariant) {
        VARIANT var;
        ULONG celtFetched;
        VariantInit(&var);

        while (pVariant->Next(1, &var, &celtFetched) == S_OK) {
            INetFwRule* pRule = nullptr;
            if (SUCCEEDED(V_DISPATCH(&var)->QueryInterface(__uuidof(INetFwRule), reinterpret_cast<void **>(&pRule)))) {
                BSTR bstrApp = nullptr;
                pRule->get_ApplicationName(&bstrApp);

                if (bstrApp) {
                    // Ortam değişkenini (örn: %ProgramFiles%) genişlet ve anında küçük harfe çevir
                    wchar_t expandedBuffer[MAX_PATH];
                    ExpandEnvironmentStringsW(bstrApp, expandedBuffer, MAX_PATH);
                    std::wstring ruleAppPath = expandedBuffer;
                    std::ranges::transform(ruleAppPath, ruleAppPath.begin(), ::tolower);

                    // Eşleşme kontrolü
                    if (!ruleAppPath.empty() && (myExePath == ruleAppPath || myExePath.find(ruleAppPath) != std::wstring::npos)) {
                        VARIANT_BOOL enabled = VARIANT_FALSE;
                        pRule->get_Enabled(&enabled);

                        if (enabled == VARIANT_TRUE) {
                            NET_FW_ACTION action;
                            pRule->get_Action(&action);

                            ruleFound = true;
                            if (action == NET_FW_ACTION_BLOCK) hasBlock = true;
                            if (action == NET_FW_ACTION_ALLOW) hasAllow = true;
                        }
                    }
                    SysFreeString(bstrApp);
                }
                pRule->Release();
            }
            VariantClear(&var);
        }
    }

    // Temizlik
    if (pVariant) pVariant->Release();
    if (pEnumerator) pEnumerator->Release();
    if (pRules) pRules->Release();
    if (pNetFwPolicy2) pNetFwPolicy2->Release();
    if (comInitialized) CoUninitialize();

    // Sonuç Mantığı
    if (hasBlock) return "engelli";
    if (hasAllow) return "izin var";
    if (!ruleFound) return "kural yok";

    return "bilinmiyor";
}

int main() {

    std::setlocale(LC_ALL, "tr_TR.UTF-8");

    std::string izin_durumu = GuvenlikDuvariKontrolNative();
    if (izin_durumu == "engelli") {

        std::cout << "Güvenlik duvarı penceresinden gerekli izni vermemişsiniz. Lütfen Denetim Masası -> Güvenlik Duvarı -> Bir uygulamanın veya özelliğin.. kısmından programı kaldırın ardından programı yeniden açın." << std::endl;
        log_yaz("Güvenlik duvarı penceresinden gerekli izni vermemişsiniz. Lütfen Denetim Masası -> Güvenlik Duvarı -> Bir uygulamanın veya özelliğin.. kısmından programı kaldırıp programı yeniden açın.");
        std::this_thread::sleep_for(std::chrono::seconds(2));
        ShellExecuteA(nullptr, "open", "control.exe", "/name Microsoft.WindowsFirewall", nullptr, SW_SHOWNORMAL);

        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(10));
        }

    }


    #ifdef _WIN32
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);
    #endif
    if (!SetConsoleCtrlHandler(ConsoleHandler, TRUE)) {
        log_yaz("[HATA] ConsoleHandler kaydedilemedi! Hata kodu: " + std::to_string(GetLastError()));
    } else {
        //log_yaz("ConsoleHandler ayarlandı.");
    }

    setTerminalTitle(L"Yerelkeşif");


    std::thread sunucu([&]() {
        aktif_thread_sayisi += 1;

        lan.kesifleridinle();
    });
    sunucu.detach();
    lankesfi::kendi_iplerimizi_al(io);


    std::thread istemci([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        aktif_thread_sayisi += 1;

        while (calismali_miyim) {
            lan.kesifistegigonder();



            // 5 saniyeyi (5000 ms), 100'er ms'lik 50 parçada bekle
            for (int i = 0; i < 50 && calismali_miyim.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

        }
        aktif_thread_sayisi -= 1;
        //log_yaz(std::format("Client çalışmayı durdurdu."));
    });
    istemci.detach();

    while (calismali_miyim || !threadtemizligi) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }

    return 0;
}
