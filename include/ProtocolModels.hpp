#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>

namespace comm {

/// @brief Haberlesme protokolundeki olay tiplerini temsil eden Enum yapisi.
/// Sayisal degerler yerine okunabilir sabitler kullanmak icin tanimlanmistir.
enum class EventType : int {
    HEARTBEAT = 0,   // Baglanti canlilik ve el sikisma (handshake) mesaji
    DATA_SEND = 1,   // Cihaz veya telemetri verisi gonderimi
    ACK       = 2,   // Gelen paketin basariyla alindigini bildiren onay mesaji
    UNKNOWN   = 99   // Tanimsiz olay tipi
};

/// @brief EventType enum degerini loglama amaciyla okunabilir metne cevirir.
inline std::string eventTypeToString(EventType type) {
    switch (type) {
        case EventType::HEARTBEAT: return "HEARTBEAT";
        case EventType::DATA_SEND: return "DATA_SEND";
        case EventType::ACK:       return "ACK";
        default:                   return "UNKNOWN";
    }
}

/// @brief Tum paketlerde zorunlu olan standart protokol basligi.
struct ProtocolHeader {
    std::string auth_token;               // Kimlik dogrulama anahtari
    uint64_t sequence_number = 0;         // Paket kaybi/mukerrer tespiti icin sira numarasi
    EventType event_type = EventType::HEARTBEAT; // Paketin islevini belirten olay tipi
};

/// @brief Protokol basligini (protocol) ve dinamik veri govdesini (payload) tasiyan ana paket modeli.
struct Packet {
    ProtocolHeader protocol;
    nlohmann::json payload = nlohmann::json::object(); // event_type'a gore degisen dinamik JSON verisi
};

// --- JSON Serialization (C++ Struct -> JSON) ---
// nlohmann::json kütüphanesinin ADL (Argument-Dependent Lookup) mekanizmasi ile otomatik donusum saglanir.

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
// Savunmaci (defensive) yaklasimla eksik anahtar veya yanlis veri tipi geldiginde exception firlatilir.

inline void from_json(const nlohmann::json& j, ProtocolHeader& h) {
    // .at() kullanimi, anahtar eksikse sessizce devam etmek yerine hata firlatilmasini saglar.
    const auto& tokenJson = j.at("auth_token");
    if (!tokenJson.is_string()) {
        throw std::runtime_error("auth_token string tipinde olmalidir.");
    }
    h.auth_token = tokenJson.get<std::string>();

    // sequence_number alani tam sayi olmali ve negatif olmamalidir.
    const auto& seqJson = j.at("sequence_number");
    if (!seqJson.is_number_integer()) {
        throw std::runtime_error("sequence_number tam sayi olmalidir.");
    }
    int64_t seqVal = seqJson.get<int64_t>();
    if (seqVal < 0) {
        throw std::runtime_error("sequence_number negatif olamaz.");
    }
    h.sequence_number = static_cast<uint64_t>(seqVal);

    // event_type alani tam sayi olmali ve EventType enum'una donusturulmelidir.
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

    // payload alaninin her zaman gecerli bir JSON objesi oldugu dogrulanir.
    const auto& payloadJson = j.at("payload");
    if (!payloadJson.is_object()) {
        throw std::runtime_error("payload bir JSON objesi olmalidir.");
    }
    p.payload = payloadJson;
}

} // namespace comm
