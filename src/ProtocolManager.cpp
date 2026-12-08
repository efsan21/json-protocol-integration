#include "ProtocolManager.hpp"

#include <iostream>
#include <utility>

namespace comm {

ProtocolManager::ProtocolManager(std::string expected_auth_token)
    : auth_token_(std::move(expected_auth_token)) {}

void ProtocolManager::registerHandler(EventType event_type, EventCallback callback) {
    handlers_[event_type] = std::move(callback);
}

void ProtocolManager::resetSessionState() {
    // Yeni baglantida sira kontrolunun sifirdan baslamasi icin -1 degerine cekilir.
    last_rx_sequence_number_ = -1;
}

bool ProtocolManager::sendPacket(SocketHandle sock, EventType event_type, const nlohmann::json& payload) {
    // 1. Protokol basligini olustur; gecerli auth_token ve guncel sequence_number otomatik enjekte edilir.
    Packet packet;
    packet.protocol.auth_token = auth_token_;
    packet.protocol.sequence_number = tx_sequence_number_;
    packet.protocol.event_type = event_type;
    packet.payload = payload.is_object() ? payload : nlohmann::json::object();

    // 2. Nesneyi JSON string formatina donustur (Serialize) ve TCP paket sinirlarinin
    // birbirine karismamasi icin mesaj sonuna '\n' ayirici karakteri ekle.
    nlohmann::json j = packet;
    std::string serialized = j.dump() + "\n";

    // 3. Soket uzerinden tum byte'lari guvenli sekilde gonder.
    if (!TcpServer::sendAll(sock, serialized)) {
        std::cerr << "[SEND ERROR] Paket gonderilemedi.\n";
        return false;
    }

    std::cout << "[SEND] Event=" << eventTypeToString(event_type)
              << " | Seq=" << tx_sequence_number_ << "\n";

    // 4. Paket basariyla iletildigi icin bir sonraki giden pakette kullanilmak uzere sayaci 1 artir.
    tx_sequence_number_++;
    return true;
}

bool ProtocolManager::processRawMessage(const std::string& raw_json) {
    if (raw_json.empty()) {
        return false;
    }

    Packet packet;

    // 1. Deserialize ve Hata Yakalama: Bozuk JSON veya sema uyumsuzlugunda uygulamanin cokmesi engellenir.
    try {
        nlohmann::json parsed = nlohmann::json::parse(raw_json);
        packet = parsed.get<Packet>();
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "[REJECT] Bozuk JSON veya eksik alan (JSON Hatasi): " << e.what() << "\n";
        return false;
    } catch (const std::exception& e) {
        std::cerr << "[REJECT] Sema dogrulama hatasi: " << e.what() << "\n";
        return false;
    }

    // 2. Guvenlik Kontrolu: Gelen auth_token, beklenen anahtarla birebir eslesmelidir.
    if (packet.protocol.auth_token != auth_token_) {
        std::cerr << "[REJECT] Gecersiz auth_token! Gelen: " << packet.protocol.auth_token << "\n";
        return false;
    }

    // 3. Sira Kontrolu (Sequence Number): Paket kaybi veya mukerrer/tekrar gonderim denetimi yapilir.
    // Not: Guvenlik/format kontrolunden gecemeyen paketler buraya ulasamadigi icin sayaci bozamaz.
    int64_t current_seq = static_cast<int64_t>(packet.protocol.sequence_number);

    if (last_rx_sequence_number_ != -1) {
        if (current_seq <= last_rx_sequence_number_) {
            std::cerr << "[WARN/REJECT] Mukerrer veya gecikmis paket tespit edildi! "
                      << "Beklenen > " << last_rx_sequence_number_
                      << ", Gelen: " << current_seq << "\n";
            return false;
        }
        if (current_seq > last_rx_sequence_number_ + 1) {
            int64_t lost_count = current_seq - (last_rx_sequence_number_ + 1);
            std::cerr << "[WARN] Paket kaybi tespit edildi! Kayip paket sayisi: " << lost_count
                      << " (Son: " << last_rx_sequence_number_ << ", Gelen: " << current_seq << ")\n";
        }
    }
    last_rx_sequence_number_ = current_seq;

    std::cout << "[RECV OK] Event=" << eventTypeToString(packet.protocol.event_type)
              << " (" << static_cast<int>(packet.protocol.event_type) << ")"
              << " | Seq=" << packet.protocol.sequence_number << "\n";

    // 4. Olay Yonetimi: event_type degerine gore kayitli is mantigi (callback/handler) tetiklenir.
    auto it = handlers_.find(packet.protocol.event_type);
    if (it != handlers_.end()) {
        it->second(packet);
    } else {
        std::cerr << "[WARN] Bu event_type icin kayitli handler bulunamadi.\n";
    }

    return true;
}

void ProtocolManager::handleClientSession(SocketHandle client_sock) {
    resetSessionState();
    std::string rx_buffer; // Parcali veya birlesik gelen TCP verilerini biriktiren tampon bellek
    char chunk[4096];

    while (true) {
#ifdef _WIN32
        int bytes_read = recv(client_sock, chunk, sizeof(chunk), 0);
#else
        ssize_t bytes_read = recv(client_sock, chunk, sizeof(chunk), 0);
#endif
        if (bytes_read <= 0) {
            std::cout << "[TCP] Istemci baglantiyi kapatti.\n";
            break;
        }

        // Gelen ham byte'lari tampona ekle.
        rx_buffer.append(chunk, static_cast<size_t>(bytes_read));

        // Tampon icinde '\n' ayiricisi bulundugu surece tam JSON paketlerini ayikla (TCP Framing).
        size_t newline_pos = 0;
        while ((newline_pos = rx_buffer.find('\n')) != std::string::npos) {
            std::string single_message = rx_buffer.substr(0, newline_pos);
            rx_buffer.erase(0, newline_pos + 1);

            // Satir sonunda '\r' varsa (CRLF durumu) temizle.
            if (!single_message.empty() && single_message.back() == '\r') {
                single_message.pop_back();
            }

            processRawMessage(single_message);
        }
    }

    TcpServer::closeSocket(client_sock);
}

} // namespace comm
