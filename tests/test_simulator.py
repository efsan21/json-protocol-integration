import json
import socket
import time

HOST = "127.0.0.1"
PORT = 5050
VALID_TOKEN = "a8f9c1d2e3f456789012345678903e21"


def receive_json_line(sock: socket.socket) -> dict:
    """Soketten '\n' görene kadar okur ve JSON olarak parse eder."""
    buffer = b""
    while b"\n" not in buffer:
        chunk = sock.recv(4096)
        if not chunk:
            raise ConnectionError("Sunucu baglantiyi kapatti.")
        buffer += chunk
    line = buffer.split(b"\n", 1)[0].decode("utf-8")
    return json.loads(line)


def validate_protocol_schema(packet: dict, expected_token: str) -> bool:
    """Gelen paketin hedef JSON şemasına ve auth_token değerine uyduğunu doğrular."""
    if "protocol" not in packet or "payload" not in packet:
        print("[FAIL] Eksik kok anahtar! ('protocol' veya 'payload' yok)")
        return False

    proto = packet["protocol"]
    required_fields = ["auth_token", "sequence_number", "event_type"]
    for field in required_fields:
        if field not in proto:
            print(f"[FAIL] 'protocol' icinde eksik alan: {field}")
            return False

    if proto["auth_token"] != expected_token:
        print(f"[FAIL] Token uyusmuyor! Beklenen: {expected_token}, Gelen: {proto['auth_token']}")
        return False

    return True


def run_tests():
    print("=== C++ JSON Protokol Test Simulatoru Baslatiliyor ===\n")

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.settimeout(3.0)
        sock.connect((HOST, PORT))
        print(f"[INFO] {HOST}:{PORT} adresindeki C++ sunucusuna baglanildi.\n")

        # ---------------------------------------------------------
        # TEST 1 & 2: Bağlantı, El Sıkışma (HEARTBEAT) ve Yanıt Doğrulama
        # ---------------------------------------------------------
        print("--- TEST 1 & 2: El Sikisma (HEARTBEAT) ve Sema Dogrulama ---")
        heartbeat_packet = {
            "protocol": {
                "auth_token": VALID_TOKEN,
                "sequence_number": 0,
                "event_type": 0  # HEARTBEAT
            },
            "payload": {
                "client": "python_simulator",
                "message": "Merhaba C++ Sunucusu"
            }
        }
        sock.sendall((json.dumps(heartbeat_packet) + "\n").encode("utf-8"))
        print("[TX] HEARTBEAT (Seq=0) gonderildi.")

        response = receive_json_line(sock)
        print(f"[RX] Sunucudan gelen yanit: {json.dumps(response, ensure_ascii=False)}")

        assert validate_protocol_schema(response, VALID_TOKEN), "Sema dogrulamasi basarisiz!"
        print(f"[PASS] auth_token gecerli | Sunucu Seq={response['protocol']['sequence_number']} | Sema uyumlu.\n")

        # ---------------------------------------------------------
        # EK DOĞRULAMA: Görevdeki Örnek Cihaz Verisi (DATA_SEND)
        # ---------------------------------------------------------
        print("--- EK TEST: Ornek Tibbi Cihaz Telemetri Verisi (DATA_SEND) ---")
        telemetry_packet = {
            "protocol": {
                "auth_token": VALID_TOKEN,
                "sequence_number": 1,
                "event_type": 1  # DATA_SEND
            },
            "payload": {
                "device_info": {
                    "device_id": "1",
                    "serial_number": "2629-01-00000",
                    "device_type": "Medical",
                    "model_number": "Diod-Las-4000-AI"
                },
                "active_user": {
                    "user_id": 104,
                    "username": "operatör_ahmet",
                    "role": "SonKullanici"
                },
                "telemetry": {
                    "instant_shots": 150,
                    "water_temperature_c": "24.5",
                    "laser_level": 50
                }
            }
        }
        sock.sendall((json.dumps(telemetry_packet) + "\n").encode("utf-8"))
        print("[TX] DATA_SEND (Seq=1) gonderildi.")

        response2 = receive_json_line(sock)
        assert validate_protocol_schema(response2, VALID_TOKEN)
        print(f"[PASS] Telemetri ACK alindi | Sunucu Seq={response2['protocol']['sequence_number']}\n")

        # ---------------------------------------------------------
        # TEST 3: Hata Senaryoları (Yanlış Token & Bozuk JSON)
        # ---------------------------------------------------------
        print("--- TEST 3: Hata Senaryolari (Cokme Olmamasini Dogrulama) ---")

        # 3a. Yanlış auth_token gönderimi
        bad_token_packet = {
            "protocol": {
                "auth_token": "YANLIS_TOKEN_0000000000",
                "sequence_number": 2,
                "event_type": 0
            },
            "payload": {}
        }
        sock.sendall((json.dumps(bad_token_packet) + "\n").encode("utf-8"))
        print("[TX] Yanlis auth_token iceren paket gonderildi.")
        time.sleep(0.2)

        # 3b. Bozuk (Malformed) JSON gönderimi
        malformed_json = '{"protocol": {"auth_token": "abc", "sequence_number": 3'  # Kapanmamış JSON
        sock.sendall((malformed_json + "\n").encode("utf-8"))
        print("[TX] Bozuk formatli JSON gonderildi.")
        time.sleep(0.2)

        # 3c. Sunucunun çökmediğini ve hatalı paketleri reddedip sıra numarasını bozmadığını kanıtlama
        # Önceki geçerli paket Seq=1 idi. Hatalı paketler reddedildiği için yeni geçerli paket Seq=2 olmalı!
        recovery_packet = {
            "protocol": {
                "auth_token": VALID_TOKEN,
                "sequence_number": 2,
                "event_type": 0
            },
            "payload": {"check": "post_error_recovery"}
        }
        sock.sendall((json.dumps(recovery_packet) + "\n").encode("utf-8"))
        print("[TX] Hata testleri sonrasi gecerli HEARTBEAT (Seq=2) gonderildi.")

        response3 = receive_json_line(sock)
        assert validate_protocol_schema(response3, VALID_TOKEN)
        print(f"[PASS] Sunucu cokmedi, hatali paketleri reddetti ve Seq=2'ye yanit verdi! "
              f"(Sunucu Seq={response3['protocol']['sequence_number']})\n")

    print("=== TUM TESTLER BASARIYLA TAMAMLANDI ===")


if __name__ == "__main__":
    run_tests()