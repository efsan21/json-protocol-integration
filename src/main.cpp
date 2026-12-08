#include "ProtocolManager.hpp"
#include "TcpSocketHelper.hpp"

#include <iostream>

int main() {
    const int PORT = 5050;
    const std::string AUTH_TOKEN = "a8f9c1d2e3f456789012345678903e21";

    comm::TcpServer server;
    if (!server.start(PORT)) {
        return 1;
    }

    comm::ProtocolManager protocol_mgr(AUTH_TOKEN);

    // İstemci soketini callback içinden ACK göndermek için tutalım
    SocketHandle active_client = INVALID_SOCK;

    // 1. HEARTBEAT (0) geldiğinde çalışacak iş mantığı
    protocol_mgr.registerHandler(comm::EventType::HEARTBEAT, [&](const comm::Packet& pkt) {
        std::cout << "  -> [HANDLER: HEARTBEAT] Sistem canlilik mesaji alindi.\n";

        nlohmann::json ack_payload = {
            {"ack_sequence", pkt.protocol.sequence_number},
            {"status", "ALIVE"}
        };
        protocol_mgr.sendPacket(active_client, comm::EventType::ACK, ack_payload);
    });

    // 2. DATA_SEND (1) geldiğinde çalışacak iş mantığı (Cihaz telemetri verisi)
    protocol_mgr.registerHandler(comm::EventType::DATA_SEND, [&](const comm::Packet& pkt) {
        std::cout << "  -> [HANDLER: DATA_SEND] Telemetri/Cihaz verisi isleniyor...\n";

        // Örnek JSON'daki cihaz ve telemetri bilgilerini güvenli şekilde okuyalım
        if (pkt.payload.contains("device_info") && pkt.payload["device_info"].contains("model_number")) {
            std::cout << "     Cihaz Modeli: " << pkt.payload["device_info"]["model_number"] << "\n";
        }
        if (pkt.payload.contains("telemetry") && pkt.payload["telemetry"].contains("water_temperature_c")) {
            std::cout << "     Su Sicakligi: " << pkt.payload["telemetry"]["water_temperature_c"] << " C\n";
        }

        nlohmann::json ack_payload = {
            {"ack_sequence", pkt.protocol.sequence_number},
            {"status", "DATA_RECEIVED"}
        };
        protocol_mgr.sendPacket(active_client, comm::EventType::ACK, ack_payload);
    });

    // Sunucu döngüsü: Test betiği bağlandıkça oturumu yönet
    while (true) {
        active_client = server.acceptClient();
        if (active_client != INVALID_SOCK) {
            protocol_mgr.handleClientSession(active_client);
            active_client = INVALID_SOCK;
        }
    }

    return 0;
}