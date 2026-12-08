#include "ProtocolManager.hpp"
#include "TcpSocketHelper.hpp"

#include <iostream>

int main() {
    // Iletisim portu ve gorevde tanimlanan standart kimlik dogrulama anahtari
    const int PORT = 5050;
    const std::string AUTH_TOKEN = "a8f9c1d2e3f456789012345678903e21";

    // TCP sunucusunu baslat
    comm::TcpServer server;
    if (!server.start(PORT)) {
        return 1;
    }

    comm::ProtocolManager protocol_mgr(AUTH_TOKEN);

    // Callback icerisinden karsi tarafa ACK cevabi donebilmek icin aktif istemci soketi tutulur
    comm::SocketHandle active_client = comm::INVALID_SOCK;

    // 1. HEARTBEAT (0) olayi icin callback kaydi: Baglanti canlilik kontrolune ACK doner
    protocol_mgr.registerHandler(comm::EventType::HEARTBEAT, [&](const comm::Packet& pkt) {
        std::cout << "  -> [HANDLER: HEARTBEAT] Sistem canlilik mesaji alindi.\n";

        nlohmann::json ack_payload = {
            {"ack_sequence", pkt.protocol.sequence_number},
            {"status", "ALIVE"}
        };
        protocol_mgr.sendPacket(active_client, comm::EventType::ACK, ack_payload);
    });

    // 2. DATA_SEND (1) olayi icin callback kaydi: Ornek tibbi cihaz telemetri verisini isler
    protocol_mgr.registerHandler(comm::EventType::DATA_SEND, [&](const comm::Packet& pkt) {
        std::cout << "  -> [HANDLER: DATA_SEND] Telemetri/Cihaz verisi isleniyor...\n";

        // Dinamik payload icerisindeki alanlara guvenli sekilde (.contains() ile) erisilir
        if (pkt.payload.contains("device_info") && pkt.payload["device_info"].contains("model_number")) {
            std::cout << "     Cihaz Modeli: " << pkt.payload["device_info"]["model_number"] << "\n";
        }
        if (pkt.payload.contains("telemetry") && pkt.payload["telemetry"].contains("water_temperature_c")) {
            std::cout << "     Su Sicakligi: " << pkt.payload["telemetry"]["water_temperature_c"] << " C\n";
        }

        // Veri alindigina dair ACK paketi gonderilir
        nlohmann::json ack_payload = {
            {"ack_sequence", pkt.protocol.sequence_number},
            {"status", "DATA_RECEIVED"}
        };
        protocol_mgr.sendPacket(active_client, comm::EventType::ACK, ack_payload);
    });

    // Ana sunucu dongusu: Yeni istemci baglantilarini sirayla kabul eder ve oturumu yonetir
    while (true) {
        active_client = server.acceptClient();
        if (active_client != comm::INVALID_SOCK) {
            protocol_mgr.handleClientSession(active_client);
            active_client = comm::INVALID_SOCK;
        }
    }

    return 0;
}
