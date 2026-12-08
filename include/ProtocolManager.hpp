#pragma once

#include "ProtocolModels.hpp"
#include "TcpSocketHelper.hpp"

#include <functional>
#include <map>
#include <string>

namespace comm {

/// @brief JSON protokol paketlerinin olusturulmasi, gonderilmesi, alinmasi,
/// guvenlik (auth_token) ve sira (sequence_number) dogrulamasindan sorumlu yonetici sinif.
class ProtocolManager {
public:
    /// @brief Gelen event_type degerine gore tetiklenecek callback fonksiyon imzasi.
    using EventCallback = std::function<void(const Packet&)>;

    /// @param expected_auth_token Gelen paketlerde dogrulanacak beklenen guvenlik anahtari.
    explicit ProtocolManager(std::string expected_auth_token);

    /// @brief Belirli bir EventType icin calisacak is mantigini (handler/callback) kaydeder.
    void registerHandler(EventType event_type, EventCallback callback);

    /// @brief Ham payload ve event_type alarak protokol basligini otomatik enjekte eder,
    /// JSON'a serilestirir ve TCP uzerinden '\n' ayiricisiyla gonderir.
    bool sendPacket(SocketHandle sock, EventType event_type, const nlohmann::json& payload);

    /// @brief Istemci soketinden gelen byte akisini okur, '\n' karakterine gore paket sinirlarini
    /// ayirir (TCP framing) ve her tam mesaji processRawMessage() ile isler.
    void handleClientSession(SocketHandle client_sock);

    /// @brief Tekil bir JSON mesajini ayristirir, guvenlik/sira kontrollerini yapar ve handler tetikler.
    bool processRawMessage(const std::string& raw_json);

    /// @brief Yeni bir istemci oturumu basladiginda gelen paket sira numarasini sifirlar.
    void resetSessionState();

private:
    std::string auth_token_;                // Beklenen ve giden paketlere eklenen yetki anahtari
    uint64_t tx_sequence_number_ = 0;       // Giden her basarili pakette otomatik +1 artan sayac
    int64_t last_rx_sequence_number_ = -1;  // Alinan son gecerli paketin sira no'su (-1: henuz paket alinmadi)
    std::map<EventType, EventCallback> handlers_; // EventType -> Callback eslesme tablosu
};

} // namespace comm
