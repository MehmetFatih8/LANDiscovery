#include "ffunctions.h"
#include <iostream>
#include <locale>
#include <asio.hpp>
#include <thread>
#include <windows.h>
#include <fstream>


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
        log_yaz(std::format("Aktif thread sayısı: {}",aktif_thread_sayisi.load()));

        // İşletim sisteminin anında öldürmesini engelle, temiz çıkış yapılmasına izin ver
        return TRUE;
    }
    return FALSE;
}
#endif


void log_yaz(const std::string& mesaj){

    std::ofstream logdosyasi("log.txt", std::ios::app);
    if (logdosyasi.is_open()) {

        logdosyasi << mesaj << std::endl;
        logdosyasi.close();

    }

}

int main() {

    std::setlocale(LC_ALL, "tr_TR.UTF-8");

#ifdef _WIN32
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);
#endif
    if (!SetConsoleCtrlHandler(ConsoleHandler, TRUE)) {
        log_yaz("[HATA] ConsoleHandler kaydedilemedi! Hata kodu: " + std::to_string(GetLastError()));
    } else {
        log_yaz("ConsoleHandler ayarlandı.");
    }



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
        log_yaz(std::format("Client çalışmayı durdurdu."));
    });
    istemci.detach();

    while (calismali_miyim || !threadtemizligi) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }



    return 0;
}
