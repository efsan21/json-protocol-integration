#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>

namespace comm {

// Olay tiplerini okunabilir hale getiren Enum yapısı
enum class EventType : int {
    HEARTBEAT = 0,   // Bağlantı canlılık kontrolü
    DATA_SEND = 1,   // Cihaz/Telemetri verisi gönderimi
    ACK       = 2,   // Alındı onayı (Acknowledge)
    UNKNOWN   = 99
};

// Enum değerini okunabilir metne çeviren yardımcı fonksiyon (Loglama için)
inline std::string eventTypeToString(EventType type) {
    switch (type) {
        case EventType::HEARTBEAT: return "HEARTBEAT";
        case EventType::DATA_SEND: return "DATA_SEND";
        case EventType::ACK:       return "ACK";
        default:                   return "UNKNOWN";
    }
}

// Protokol başlık modeli
struct ProtocolHeader {
    std::string auth_token;
    uint64_t sequence_number = 0;
    EventType event_type = EventType::HEARTBEAT;
};

// Tüm paketi temsil eden ana veri yapısı
struct Packet {
    ProtocolHeader protocol;
    nlohmann::json payload = nlohmann::json::object();
};

// --- JSON Serialization (C++ Struct -> JSON) ---
inline void to_json(nlohmann::json& j, const ProtocolHeader& h) {
    j = nlohmann::json{
        {"auth_token", h.auth_token},
        {"sequence_number", h.sequence_number},
        {"event_type", static_cast<int>(h.event_type)}
    };
}

inline void to_json(nlohmann::json& j, const Packet& p) {
    j = nlohmann::json{
        {"protocol", p.protocol},
        {"payload", p.payload}
    };
}

// --- JSON Deserialization (JSON -> C++ Struct) ---
inline void from_json(const nlohmann::json& j, ProtocolHeader& h) {
    // .at() kullanıyoruz; anahtar yoksa exception fırlatır, sessizce hata yapmaz.
    const auto& tokenJson = j.at("auth_token");
    if (!tokenJson.is_string()) {
        throw std::runtime_error("auth_token string tipinde olmalidir.");
    }
    h.auth_token = tokenJson.get<std::string>();

    const auto& seqJson = j.at("sequence_number");
    if (!seqJson.is_number_integer()) {
        throw std::runtime_error("sequence_number tam sayi olmalidir.");
    }
    int64_t seqVal = seqJson.get<int64_t>();
    if (seqVal < 0) {
        throw std::runtime_error("sequence_number negatif olamaz.");
    }
    h.sequence_number = static_cast<uint64_t>(seqVal);

    const auto& eventJson = j.at("event_type");
    if (!eventJson.is_number_integer()) {
        throw std::runtime_error("event_type tam sayi olmalidir.");
    }
    h.event_type = static_cast<EventType>(eventJson.get<int>());
}

inline void from_json(const nlohmann::json& j, Packet& p) {
    if (!j.is_object()) {
        throw std::runtime_error("Kok JSON bir obje olmalidir.");
    }
    p.protocol = j.at("protocol").get<ProtocolHeader>();

    const auto& payloadJson = j.at("payload");
    if (!payloadJson.is_object()) {
        throw std::runtime_error("payload bir JSON objesi olmalidir.");
    }
    p.payload = payloadJson;
}

} // namespace comm