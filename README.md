# JSON İletişim Protokolü Entegrasyonu (C++ & Python)

Bu proje, sistemler arası TCP soket tabanlı standart bir JSON haberleşme protokolünün C++17 ile geliştirilmesini ve Python tabanlı bir test simülatörü ile doğrulanmasını içerir.

## Proje Yapısı

- CMakeLists.txt: CMake yapılandırma dosyası
- include/nlohmann/json.hpp: JSON serileştirme/ayrıştırma kütüphanesi
- include/ProtocolModels.hpp: ProtocolHeader, Packet modelleri ve EventType enum
- include/ProtocolManager.hpp: Protokol yönetimi sınıf tanımı
- include/TcpSocketHelper.hpp: Cross-platform (Windows/Linux) TCP soket yardımcısı
- src/ProtocolManager.cpp: Send/Receive, doğrulama, sıra ve güvenlik kontrolleri
- src/main.cpp: TCP Sunucu ve Event Handler (callback) tanımları
- tests/test_simulator.py: Python doğrulama ve hata simülasyonu betiği

## Mimari ve Tasarım Notları

- Paket Sınırlandırma (TCP Framing): TCP akış tabanlı bir protokol olduğundan, mesajların birbirine karışmasını önlemek amacıyla her JSON paketinin sonuna \n (new-line) ayırıcısı eklenmekte ve alıcı tarafta tampon bellek (rx_buffer) üzerinden satır bazlı ayrıştırma yapılmaktadır.
- Güvenlik ve Sıra Kontrolü:
  - Gelen her pakette auth_token doğrulanır; eşleşmeyen paketler reddedilir.
  - sequence_number takibi ile mükerrer paketler reddedilir ve sıra atlamalarında paket kaybı uyarısı üretilir.
  - Bozuk JSON veya şema dışı tip/alan durumları try-catch blokları ile yakalanarak uygulamanın çökmesi engellenir.
- Örnek Cihaz Verisi Uyumluluğu: Referans alınan tıbbi cihaz verisindeki (device_info, active_user, telemetry vb.) alanlar, belirlenen standart protokol şemasına tam uyum sağlamak amacıyla payload nesnesi içerisine konumlandırılmıştır.

## Derleme ve Çalıştırma

### 1. C++ Sunucusunu Derleme

CMake ile (Önerilen):

    cmake -B build
    cmake --build build

Windows Developer PowerShell (cl) ile:

    cl /utf-8 /std:c++17 /EHsc /Iinclude src\main.cpp src\ProtocolManager.cpp ws2_32.lib /Fe:build\protocol_server.exe

Linux / MinGW (g++) ile:

    g++ -std=c++17 -Iinclude src/main.cpp src/ProtocolManager.cpp -o protocol_server

### 2. Sunucuyu Başlatma

CMake (Visual Studio) derlemesi sonrası:

    .\build\Debug\protocol_server.exe

Sunucu varsayılan olarak 5050 portunda dinlemeye başlayacaktır.

### 3. Python Test Simülatörünü Çalıştırma

Sunucu çalışırken ikinci bir terminal açarak test betiğini çalıştırın:

    python tests/test_simulator.py

### Test Kapsamı

1. Bağlantı ve El Sıkışma: Geçerli HEARTBEAT paketi gönderimi ve ACK doğrulaması.
2. Telemetri ve Şema Doğrulama: Örnek tıbbi cihaz (Diod-Las-4000-AI) verisi ile DATA_SEND gönderimi, auth_token, sequence_number ve JSON şema kontrolü.
3. Hata Senaryoları: Geçersiz auth_token ve bozuk formatlı JSON gönderilerek sunucunun çökmeden paketleri reddettiğinin ve sonraki geçerli pakete sağlıklı yanıt verdiğinin doğrulanması.
