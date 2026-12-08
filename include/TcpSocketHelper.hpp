#pragma once

#include <iostream>
#include <string>

// Windows (Winsock2) ve Linux/macOS (POSIX) soket API farkliliklarini soyutlayan makro yapisi
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    using SocketHandle = SOCKET;
    constexpr SocketHandle INVALID_SOCK = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    using SocketHandle = int;
    constexpr SocketHandle INVALID_SOCK = -1;
#endif

namespace comm {

/// @brief Cross-platform TCP sunucu yonetimi ve guvenli veri gonderimi saglayan yardimci sinif.
class TcpServer {
public:
    TcpServer() {
#ifdef _WIN32
        // Windows ortaminda soket kutuphanesini (Winsock 2.2) baslatir.
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }

    ~TcpServer() {
        closeSocket(server_sock_);
#ifdef _WIN32
        WSACleanup();
#endif
    }

    /// @brief Belirtilen TCP portunda soket olusturur, baglar (bind) ve dinlemeye (listen) baslar.
    bool start(int port) {
        server_sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (server_sock_ == INVALID_SOCK) {
            std::cerr << "[TCP] Soket olusturulamadi.\n";
            return false;
        }

        // Sunucu yeniden baslatildiginda portun kilitli kalmasini (Address already in use) onler.
        int opt = 1;
#ifdef _WIN32
        setsockopt(server_sock_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
        setsockopt(server_sock_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY; // Tum ag arayuzlerinden gelen baglantilari kabul et
        addr.sin_port = htons(static_cast<uint16_t>(port));

        if (bind(server_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            std::cerr << "[TCP] Port baglanamadi (bind hatasi): " << port << "\n";
            return false;
        }

        if (listen(server_sock_, 5) < 0) {
            std::cerr << "[TCP] Dinleme baslatilamadi (listen hatasi).\n";
            return false;
        }

        std::cout << "[TCP] Sunucu " << port << " portunda dinliyor...\n";
        return true;
    }

    /// @brief Gelen bir istemci baglantisini kabul eder ve istemci soket tanimlayicisini doner.
    SocketHandle acceptClient() {
        sockaddr_in client_addr{};
#ifdef _WIN32
        int len = sizeof(client_addr);
#else
        socklen_t len = sizeof(client_addr);
#endif
        SocketHandle client = accept(server_sock_, reinterpret_cast<sockaddr*>(&client_addr), &len);
        if (client != INVALID_SOCK) {
            char ip_str[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &client_addr.sin_addr, ip_str, sizeof(ip_str));
            std::cout << "[TCP] Yeni istemci baglandi: " << ip_str << "\n";
        }
        return client;
    }

    /// @brief TCP'de tek send() cagrisi tum veriyi gondermeyebilecegi icin tum byte'lar gidene kadar donguyle gonderir.
    static bool sendAll(SocketHandle sock, const std::string& data) {
        size_t total_sent = 0;
        while (total_sent < data.size()) {
#ifdef _WIN32
            int sent = send(sock, data.data() + total_sent, static_cast<int>(data.size() - total_sent), 0);
#else
            ssize_t sent = send(sock, data.data() + total_sent, data.size() - total_sent, 0);
#endif
            if (sent <= 0) return false;
            total_sent += static_cast<size_t>(sent);
        }
        return true;
    }

    /// @brief Acik olan soketi platforma uygun sekilde kapatir.
    static void closeSocket(SocketHandle sock) {
        if (sock != INVALID_SOCK) {
#ifdef _WIN32
            closesocket(sock);
#else
            close(sock);
#endif
        }
    }

private:
    SocketHandle server_sock_ = INVALID_SOCK;
};

} // namespace comm
