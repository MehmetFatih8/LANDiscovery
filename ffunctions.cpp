//
// Created by MehmetFatih on 26.08.2026.
//

#include "ffunctions.h"
#include <iostream>
#include <string>
#include <asio.hpp>
#include <algorithm>



lankesfi::lankesfi(asio::io_context& io_context)
    :socket(io_context),
    udp_port(8888),
    broadcast_endpoint(asio::ip::address_v4::broadcast(), udp_port),
    kesifistegi("p2p_kesif"),
    kesifkarsiligi("p2p_karsilik")
{
    try {
        socket.open(asio::ip::udp::v4());
        socket.set_option(asio::socket_base::broadcast(true));
        socket.set_option(asio::socket_base::reuse_address(true));
    } catch (std::exception& e) {
        std::cerr << "Hata alındı: " << e.what() << std::endl;
    }




}

static bool vector_iceriyor_mu(const std::vector<std::string>& liste, const std::string& aranan) {
    if (std::ranges::find(liste, aranan) != liste.end()) {
        return true;
    } else {
        return false;
    }
}



void lankesfi::kesifistegigonder() {
    try {

        socket.send_to(asio::buffer(kesifistegi), broadcast_endpoint);

    } catch (std::exception& e) {
        std::cerr << "Hata alındı: " << e.what() << std::endl;
    }

}


void lankesfi::kesifleridinle() {
    try {


        socket.bind(asio::ip::udp::endpoint(asio::ip::udp::v4(), udp_port));

        std::array<char, 1024> receive_buffer{};
        asio::ip::udp::endpoint gelen_endpoint;

        std::cout << "Ağ dinleniyor." << std::endl;
        bool ip_gecerli_mi{false};

        while (calismali_miyim) {

            size_t len = socket.receive_from(asio::buffer(receive_buffer), gelen_endpoint);
            std::string mesaj(receive_buffer.data(), len);
            std::string gelenip = gelen_endpoint.address().to_string();

            for (const auto& ipmiz: kendi_ipimiz) {
                if (ipmiz == gelenip) {
                    log_yaz("Kendimize keşif atmışız");
                    ip_gecerli_mi = false;
                } else {
                    ip_gecerli_mi = true;
                }

            }

            if (mesaj == kesifistegi && ip_gecerli_mi) {

                asio::ip::udp::endpoint kesifecevap(gelen_endpoint.address(), udp_port);
                socket.send_to(asio::buffer(kesifkarsiligi), kesifecevap);

            }

            else if (mesaj == kesifkarsiligi) {

                if (!vector_iceriyor_mu(kesfedilen_ipler, gelenip)) {

                    kesfedilen_ipler.push_back(gelenip);
                    log_yaz(std::format("{} başka bir bilgisayar ve listeye eklendi.", gelenip));
                    std::cout << gelenip << " ile eşlendi." << std::endl;

                }
            }

        }




    } catch (std::exception& e) {
        aktif_thread_sayisi -= 1;
        if (std::string_view(e.what()).find("receive_from") != std::string_view::npos) {

            log_yaz(std::format("Server çalışmayı durdurdu."));
        } else {
            log_yaz(std::format("Server çalışmayı durdurdu. {}", e.what()));
        }

        std::cerr << "Hata alındı: " << e.what() << std::endl;
    }

}

void lankesfi::socketikapat() {
    socket.close();

}

void lankesfi::kendi_iplerimizi_al(asio::io_context& io2) {
    try {
        asio::ip::udp::resolver resolver(io2);
        auto results = resolver.resolve(asio::ip::host_name(), "");

        // Modern range-based for döngüsü ile gelen sonuçları geziyoruz:
        for (const auto& entry : results) {
            auto addr = entry.endpoint().address();

            // Sadece IPv4 adreslerini alalım (192.168.x.x vb.)
            if (addr.is_v4()) {
                kendi_ipimiz.push_back(addr.to_string());
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "IP çözümlenemedi: " << e.what() << std::endl;
    }
}


