//
// Created by MehmetFatih on 26.08.2026.
//

#ifndef CPP_FFUNCTIONS_H
#define CPP_FFUNCTIONS_H
#include <string>
#include <asio.hpp>
#include <atomic>

extern std::atomic<bool> calismali_miyim;
extern std::atomic<int> aktif_thread_sayisi;
void log_yaz(const std::string& mesaj);
inline std::vector<std::string> kendi_ipimiz;
inline std::vector<std::string> kesfedilen_ipler;


class lankesfi {
    private:
        asio::ip::udp::socket socket;
        const int udp_port;
        asio::ip::udp::endpoint broadcast_endpoint;
        const std::string kesifistegi;
        const std::string kesifkarsiligi;

    public:
        lankesfi(asio::io_context& io_context);
        void socketikapat();
        void kesifistegigonder();
        void kesifleridinle();
        static void kendi_iplerimizi_al(asio::io_context& io2);

};

#endif //CPP_FFUNCTIONS_H
