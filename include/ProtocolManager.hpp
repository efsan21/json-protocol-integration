#pragma once

#include "ProtocolModels.hpp"
#include "TcpSocketHelper.hpp"

#include <functional>
#include <map>
#include <string>

namespace comm {

class ProtocolManager {
public:
    // Event tetiklendiğinde çağrılacak callback fonksiyon tipi
    using EventCallback = std::function<void(const Packet&)>;

    explicit ProtocolManager(std::string expected_auth_token);

    // Olay tipine göre iş mantığı (handler) kaydetme
    void registerHandler(EventType event_type, EventCallback callback);

    // Adım 2: Veri Gönderme (Serialize & Send)
    bool sendPacket(SocketHandle sock, EventType event_type, const nlohmann::json& payload);

    // Adım 3: İstemci bağlantısını dinleme ve gelen paketleri işleme
    void handleClientSession(SocketHandle client_sock);

    // Tekil ham bir JSON satırını ayrıştırma ve doğrulama (Test edilebilirlik için public)
    bool processRawMessage(const std::string& raw_json);

    // Yeni bağlantı başladığında sıra numarası takibini sıfırlar
    void resetSessionState();

private:
    std::string auth_token_;
    uint64_t tx_sequence_number_ = 0;       // Giden paket sayacı (otomatik +1 artar)
    int64_t last_rx_sequence_number_ = -1;  // Gelen son paket numarası (-1 = henüz paket gelmedi)
    std::map<EventType, EventCallback> handlers_;
};

} // namespace comm