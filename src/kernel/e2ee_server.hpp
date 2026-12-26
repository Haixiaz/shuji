#pragma once
// Native Winsock2 + Windows CNG AES-256-GCM E2EE LAN Server (0.0.0.0:18792) for ShuJi v1.1.0
// Wire envelope: { v: 1, dev, seq, ts, iv, tag, ct } with AAD "v|dev|seq|ts" + ReplayGuard sliding window (256)
// Supports lossless :18790 pairing import + encrypted mobile push event queue (hub_ask / vd_review / tidal_handoff)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "../common/json.hpp"
#include "../common/win_util.hpp"
#include "skill_doc.hpp"

namespace shuji {

class ReplayGuard {
public:
    static constexpr int64_t kWindowSize = 256;

    bool check_and_accept(const std::string& channel, int64_t seq) {
        if (seq < 1) return false;
        std::lock_guard<std::mutex> lk(mu_);
        auto& st = channels_[channel];
        if (st.seen.count(seq)) return false;
        if (st.max_seq > 0 && seq <= st.max_seq - kWindowSize) return false;
        st.seen.insert(seq);
        if (seq > st.max_seq) {
            st.max_seq = seq;
            int64_t floor_seq = st.max_seq - kWindowSize;
            for (auto it = st.seen.begin(); it != st.seen.end(); ) {
                if (*it <= floor_seq) it = st.seen.erase(it);
                else ++it;
            }
        }
        return true;
    }

private:
    struct State {
        int64_t max_seq = 0;
        std::set<int64_t> seen;
    };
    std::mutex mu_;
    std::map<std::string, State> channels_;
};

class E2eeDeviceStore {
public:
    static std::filesystem::path store_path() {
        return resolve_state_dir() / L"e2ee_devices.json";
    }

    static Json load_raw() {
        Json j = Json::parse_or_null(read_text_file(store_path(), 512 * 1024));
        if (!j.is_object() || !j.at_or_null("devices").is_object()) {
            j = Json::object();
            j["version"] = 1;
            j["devices"] = Json::object();
        }
        return j;
    }

    static bool save_raw(const Json& j) {
        return write_text_file(store_path(), j.dump() + "\n");
    }

    static Json pair_device(const std::string& name, const std::string& explicit_dev_id = "") {
        std::lock_guard<std::mutex> lk(mu());
        Json j = load_raw();
        std::string dev_id = explicit_dev_id.empty()
            ? ("dl_" + generate_uuid_v4().substr(0, 8))
            : explicit_dev_id;
        uint8_t raw_key[32] = {};
        cng_random_bytes(raw_key, 32);
        std::string key_b64 = base64_encode(raw_key, 32);

        Json rec = Json::object();
        rec["dev_id"] = dev_id;
        rec["name"] = name.empty() ? "ShuJi Companion Mobile" : name;
        rec["masterKeyB64"] = key_b64;
        rec["paired_at"] = now_iso8601();
        j["devices"][dev_id] = rec;
        save_raw(j);

        Json out = Json::object();
        out["ok"] = true;
        out["dev_id"] = dev_id;
        out["name"] = rec.get_str("name");
        out["master_key_b64"] = key_b64;
        out["lan_port"] = 18792;
        out["paired_at"] = rec.get_str("paired_at");
        return out;
    }

    // Lossless migration import from legacy :18790 pairing store (zero QR rescan!)
    static Json import_device(const std::string& dev_id, const std::string& name,
                              const std::string& master_key_b64, const std::string& paired_at = "",
                              const std::string& migrated_from = ":18790") {
        Json out = Json::object();
        std::vector<uint8_t> decoded;
        if (dev_id.empty() || !base64_decode(master_key_b64, decoded) || decoded.size() != 32) {
            out["ok"] = false;
            out["error"] = "INVALID_DEV_ID_OR_32BYTE_KEY";
            return out;
        }
        std::lock_guard<std::mutex> lk(mu());
        Json j = load_raw();
        Json rec = Json::object();
        rec["dev_id"] = dev_id;
        rec["name"] = name.empty() ? "ShuJi Companion Mobile" : name;
        rec["masterKeyB64"] = master_key_b64;
        rec["paired_at"] = paired_at.empty() ? now_iso8601() : paired_at;
        rec["migrated_from"] = migrated_from;
        j["devices"][dev_id] = rec;
        save_raw(j);

        out["ok"] = true;
        out["dev_id"] = dev_id;
        out["name"] = rec.get_str("name");
        out["lan_port"] = 18792;
        out["key_fingerprint"] = sha256_hex(decoded.data(), decoded.size()).substr(0, 12);
        return out;
    }

    static Json unpair_device(const std::string& dev_id) {
        std::lock_guard<std::mutex> lk(mu());
        Json j = load_raw();
        Json next_devs = Json::object();
        bool removed = false;
        for (const auto& [k, v] : j.at_or_null("devices").as_object()) {
            if (k == dev_id) { removed = true; continue; }
            next_devs[k] = v;
        }
        j["devices"] = std::move(next_devs);
        save_raw(j);
        Json out = Json::object();
        out["ok"] = removed;
        out["dev_id"] = dev_id;
        return out;
    }

    static std::string lookup_key(const std::string& dev_id) {
        std::lock_guard<std::mutex> lk(mu());
        Json j = load_raw();
        const auto& devs = j.at_or_null("devices");
        if (!devs.is_object()) return {};
        const auto& rec = devs.at_or_null(dev_id);
        return rec.is_object() ? rec.get_str("masterKeyB64") : std::string();
    }

    static Json list_public_devices() {
        std::lock_guard<std::mutex> lk(mu());
        Json j = load_raw();
        Json arr = Json::array();
        if (j.at_or_null("devices").is_object()) {
            for (const auto& [k, v] : j.at_or_null("devices").as_object()) {
                Json item = Json::object();
                item["dev_id"] = k;
                item["name"] = v.get_str("name");
                item["paired_at"] = v.get_str("paired_at");
                if (!v.get_str("migrated_from").empty()) {
                    item["migrated_from"] = v.get_str("migrated_from");
                }
                std::vector<uint8_t> raw;
                if (base64_decode(v.get_str("masterKeyB64"), raw) && raw.size() == 32) {
                    item["key_fingerprint"] = sha256_hex(raw.data(), 32).substr(0, 12);
                }
                arr.push_back(std::move(item));
            }
        }
        return arr;
    }

private:
    static std::mutex& mu() {
        static std::mutex m;
        return m;
    }
};

class E2eeCodec {
public:
    static constexpr int kProtoVersion = 1;
    static constexpr int64_t kMaxSkewMs = 5 * 60 * 1000;

    static std::string build_aad(int v, const std::string& dev, int64_t seq, int64_t ts) {
        return std::to_string(v) + "|" + dev + "|" + std::to_string(seq) + "|" + std::to_string(ts);
    }

    static bool encrypt_envelope(const std::string& dev, const std::string& master_key_b64,
                                 int64_t seq, const Json& payload, Json& env_out, int64_t ts = 0) {
        std::vector<uint8_t> key;
        if (!base64_decode(master_key_b64, key) || key.size() != 32) return false;
        std::vector<uint8_t> iv(12);
        if (!cng_random_bytes(iv.data(), 12)) return false;
        if (ts == 0) ts = now_epoch_ms();

        std::string aad = build_aad(kProtoVersion, dev, seq, ts);
        std::vector<uint8_t> ct, tag;
        if (!aes256_gcm_encrypt(key, iv, aad, payload.dump(), ct, tag)) return false;

        env_out = Json::object();
        env_out["v"] = kProtoVersion;
        env_out["dev"] = dev;
        env_out["seq"] = seq;
        env_out["ts"] = ts;
        env_out["iv"] = base64_encode(iv.data(), iv.size());
        env_out["tag"] = base64_encode(tag.data(), tag.size());
        env_out["ct"] = base64_encode(ct.data(), ct.size());
        return true;
    }

    static Json decrypt_envelope(const Json& env, const std::string& master_key_b64,
                                 ReplayGuard* guard = nullptr, int64_t now_ms = 0) {
        Json res = Json::object();
        if (!env.is_object()) { res["ok"] = false; res["reason"] = "invalid_envelope"; return res; }
        int v = static_cast<int>(env.get_int("v", 0));
        std::string dev = env.get_str("dev");
        int64_t seq = env.get_int("seq", 0);
        int64_t ts = env.get_int("ts", 0);
        if (v != kProtoVersion) { res["ok"] = false; res["reason"] = "unsupported_version"; return res; }
        if (dev.empty() || seq < 1) { res["ok"] = false; res["reason"] = "invalid_header"; return res; }
        if (now_ms == 0) now_ms = now_epoch_ms();
        if (std::llabs(now_ms - ts) > kMaxSkewMs) { res["ok"] = false; res["reason"] = "clock_skew"; return res; }

        std::vector<uint8_t> key, iv, tag, ct;
        if (!base64_decode(master_key_b64, key) || key.size() != 32 ||
            !base64_decode(env.get_str("iv"), iv) || iv.size() != 12 ||
            !base64_decode(env.get_str("tag"), tag) || tag.size() != 16 ||
            !base64_decode(env.get_str("ct"), ct)) {
            res["ok"] = false; res["reason"] = "invalid_crypto_params"; return res;
        }

        std::string plain;
        std::string aad = build_aad(v, dev, seq, ts);
        if (!aes256_gcm_decrypt(key, iv, aad, ct, tag, plain)) {
            res["ok"] = false; res["reason"] = "auth_failed"; return res;
        }
        if (guard && !guard->check_and_accept(dev, seq)) {
            res["ok"] = false; res["reason"] = "replay_rejected"; return res;
        }

        res["ok"] = true;
        res["payload"] = Json::parse_or_null(plain);
        res["dev"] = dev;
        res["seq"] = seq;
        return res;
    }
};

class NativeE2eeLanServer {
public:
    using RpcCallback = std::function<Json(const std::string& method, const Json& params, const std::string& dev_id)>;
    static constexpr size_t kMaxBodyBytes = 4 * 1024 * 1024;

    explicit NativeE2eeLanServer(RpcCallback cb) : cb_(std::move(cb)) {}
    ~NativeE2eeLanServer() { stop(); }

    void start(uint16_t port = 18792) {
        port_ = port;
        running_.store(true);
        th_ = std::thread([this]() { run_loop(); });
    }

    void stop() {
        running_.store(false);
        if (listen_sock_ != INVALID_SOCKET) {
            closesocket(listen_sock_);
            listen_sock_ = INVALID_SOCKET;
        }
        if (th_.joinable()) th_.join();
    }

    bool is_listening() const { return listening_.load(); }
    uint16_t port() const { return port_; }

private:
    void run_loop() {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;
        listen_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listen_sock_ == INVALID_SOCKET) { WSACleanup(); return; }

        int yes = 1;
        setsockopt(listen_sock_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port_);
        if (bind(listen_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(listen_sock_, 16) != 0) {
            closesocket(listen_sock_);
            listen_sock_ = INVALID_SOCKET;
            WSACleanup();
            return;
        }
        listening_.store(true);

        while (running_.load()) {
            SOCKET cli = accept(listen_sock_, nullptr, nullptr);
            if (cli == INVALID_SOCKET) break;
            std::thread([this, cli]() { handle_client(cli); }).detach();
        }
        listening_.store(false);
        WSACleanup();
    }

    static bool read_full_http_request(SOCKET cli, std::string& header_out, std::string& body_out) {
        std::string buf_all;
        char tmp[8192];
        size_t hdr_end = std::string::npos;
        size_t content_len = 0;

        while (hdr_end == std::string::npos) {
            int n = recv(cli, tmp, sizeof(tmp), 0);
            if (n <= 0) return false;
            buf_all.append(tmp, n);
            hdr_end = buf_all.find("\r\n\r\n");
            if (buf_all.size() > 65536 && hdr_end == std::string::npos) return false;
        }

        header_out = buf_all.substr(0, hdr_end);
        body_out = buf_all.substr(hdr_end + 4);

        std::string lo = to_lower_ascii(header_out);
        size_t cl_pos = lo.find("content-length:");
        if (cl_pos != std::string::npos) {
            size_t line_end = lo.find("\r\n", cl_pos);
            std::string val = lo.substr(cl_pos + 15, (line_end == std::string::npos ? lo.size() : line_end) - (cl_pos + 15));
            content_len = static_cast<size_t>(std::strtoull(val.c_str(), nullptr, 10));
        }
        if (content_len > kMaxBodyBytes) return false;

        while (body_out.size() < content_len) {
            int n = recv(cli, tmp, sizeof(tmp), 0);
            if (n <= 0) break;
            body_out.append(tmp, n);
            if (body_out.size() > kMaxBodyBytes) return false;
        }
        if (content_len > 0 && body_out.size() > content_len) {
            body_out.resize(content_len);
        }
        return true;
    }

    void handle_client(SOCKET cli) {
        DWORD timeout = 5000;
        setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

        std::string hdr, body;
        if (!read_full_http_request(cli, hdr, body)) {
            closesocket(cli);
            return;
        }

        std::string status_line = "200 OK";
        std::string body_out;
        if (hdr.rfind("GET /health", 0) == 0) {
            auto pub_devs = E2eeDeviceStore::list_public_devices();
            Json h = Json::object();
            h["ok"] = true;
            h["service"] = "shujid-e2ee";
            h["version"] = kShujiVersion;
            h["protocol"] = "AES-256-GCM-AAD-v1";
            h["lan_bind"] = "0.0.0.0:" + std::to_string(port_);
            h["paired_devices"] = static_cast<int>(pub_devs.as_array().size());
            h["devices"] = std::move(pub_devs);
            body_out = h.dump();
        } else if (hdr.rfind("POST /api/e2ee/rpc", 0) == 0) {
            Json in = Json::parse_or_null(body);
            Json env = (in.is_object() && in.contains("envelope")) ? in.at_or_null("envelope") : in;
            std::string dev = env.is_object() ? env.get_str("dev") : "";
            std::string key = dev.empty() ? std::string() : E2eeDeviceStore::lookup_key(dev);
            if (key.empty()) {
                status_line = "401 Unauthorized";
                Json err = Json::object();
                err["ok"] = false;
                err["reason"] = "unknown_paired_device";
                body_out = err.dump();
            } else {
                Json dec = E2eeCodec::decrypt_envelope(env, key, &replay_);
                if (!dec.get_bool("ok")) {
                    status_line = "403 Forbidden";
                    body_out = dec.dump();
                } else {
                    Json p = dec.at_or_null("payload");
                    std::string dev_id = dec.get_str("dev");
                    Json ans = cb_(p.get_str("method", "get_snapshot"), p.at_or_null("params"), dev_id);
                    Json out_env;
                    E2eeCodec::encrypt_envelope(dev_id, key, dec.get_int("seq") + 1, ans, out_env);
                    Json wrap = Json::object();
                    wrap["ok"] = true;
                    wrap["envelope"] = std::move(out_env);
                    body_out = wrap.dump();
                }
            }
        } else {
            status_line = "404 Not Found";
            body_out = R"({"ok":false,"error":"not_found"})";
        }

        std::string resp =
            "HTTP/1.1 " + status_line + "\r\n"
            "Content-Type: application/json; charset=utf-8\r\n"
            "Content-Length: " + std::to_string(body_out.size()) + "\r\n"
            "Connection: close\r\n\r\n" + body_out;
        size_t sent = 0;
        while (sent < resp.size()) {
            int n = send(cli, resp.data() + sent, static_cast<int>(resp.size() - sent), 0);
            if (n <= 0) break;
            sent += static_cast<size_t>(n);
        }
        closesocket(cli);
    }

    RpcCallback cb_;
    uint16_t port_ = 18792;
    SOCKET listen_sock_ = INVALID_SOCKET;
    std::atomic<bool> running_{ false };
    std::atomic<bool> listening_{ false };
    std::thread th_;
    ReplayGuard replay_;
};

} // namespace shuji
