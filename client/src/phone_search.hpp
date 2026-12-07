#pragma once
// Búsqueda desde el móvil: la consola sirve una página web mínima en la red local (puerto 8135).
// El móvil la abre escaneando el QR de la pantalla Buscar y dicta con el micrófono de su propio
// teclado; la Xbox solo recibe el texto. Sin servicios externos y sin reconocimiento de voz local.
#include <SDL3/SDL.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include "i18n.hpp"
#include "yt/thread.hpp"
#ifdef __XSDK__
#include <xsdk/net.h>
#endif

struct PhoneSearch {
    static constexpr int basePort = 8135;
    static constexpr size_t maxQuery = 200;
    SDL_Mutex* mu = SDL_CreateMutex();
    SDL_Thread* thread = nullptr;
    std::atomic_bool quit{false};
    std::atomic_int lang{0};
    std::string token, ip, pending;
    std::deque<std::string> keys;  // botões do mini controle: up, down, left, right, ok, back
    int port = 0;
    uint64_t revision = 0;  // muda quando a URL muda (IP ou porta)

    void start() {
        static const char alphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";
        for (int i = 0; i < 6; ++i) token += alphabet[SDL_rand(int(sizeof(alphabet) - 1))];
        if (const char* fixed = SDL_getenv("XT_PHONE_TOKEN")) if (*fixed) token = fixed;  // pruebas automáticas
        thread = yt::worker([](void* p) { static_cast<PhoneSearch*>(p)->run(); return 0; }, "phone-search", this);
    }
    void close() {
        if (!mu) return;
        quit = true;
        if (thread) SDL_WaitThread(thread, nullptr);
        thread = nullptr; SDL_DestroyMutex(mu); mu = nullptr;
    }
    ~PhoneSearch() { close(); }

    // URL para o QR; vazia enquanto não houver rede ou porta aberta.
    std::string url(uint64_t* rev = nullptr) {
        SDL_LockMutex(mu);
        std::string u = ip.empty() || !port ? std::string{} : "http://" + ip + ":" + std::to_string(port) + "/?k=" + token;
        if (rev) *rev = revision;
        SDL_UnlockMutex(mu);
        return u;
    }
    // Um botão por quadro, na ordem em que o celular mandou.
    bool takeKey(std::string& out) {
        SDL_LockMutex(mu);
        bool got = !keys.empty();
        if (got) { out = keys.front(); keys.pop_front(); }
        SDL_UnlockMutex(mu);
        return got;
    }
    bool take(std::string& out) {
        SDL_LockMutex(mu);
        bool got = !pending.empty();
        if (got) { out.swap(pending); pending.clear(); }
        SDL_UnlockMutex(mu);
        return got;
    }

    static std::string localIp() {
#ifdef __XSDK__
        in_addr address{}; char text[INET_ADDRSTRLEN]{};
        return !xsdk_net_address(&address) && address.s_addr && address.s_addr != htonl(INADDR_BROADCAST) &&
            ::inet_ntop(AF_INET, &address, text, sizeof(text)) ? std::string(text) : std::string{};
#else
        // UDP "conectado" não envia nada: só pede ao sistema a interface que levaria à internet.
        int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (fd < 0) return {};
        sockaddr_in remote{}; remote.sin_family = AF_INET; remote.sin_port = htons(53);
        ::inet_pton(AF_INET, "8.8.8.8", &remote.sin_addr);
        sockaddr_in local{}; socklen_t size = sizeof(local);
        bool ok = ::connect(fd, reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) == 0 &&
            ::getsockname(fd, reinterpret_cast<sockaddr*>(&local), &size) == 0;
        ::close(fd);
        char text[INET_ADDRSTRLEN]{};
        return ok && local.sin_addr.s_addr && ::inet_ntop(AF_INET, &local.sin_addr, text, sizeof(text)) ? std::string(text) : std::string{};
#endif
    }

    static std::string html(const char* s) {
        std::string out;
        for (const char* p = s; *p; ++p) {
            if (*p == '&') out += "&amp;"; else if (*p == '<') out += "&lt;"; else if (*p == '>') out += "&gt;";
            else if (*p == '"') out += "&quot;"; else if (*p == '\'') out += "&#39;"; else out += *p;
        }
        return out;
    }
    static std::string js(const char* s) {  // literal de string JavaScript entre aspas simples
        std::string out;
        for (const char* p = s; *p; ++p) {
            if (*p == '\\' || *p == '\'') { out += '\\'; out += *p; }
            else if (*p == '<') out += "\\u003c"; else out += *p;
        }
        return out;
    }
    std::string page() const {
        auto l = i18n::Lang(lang.load());
        auto t = [&](i18n::Key k) { return html(i18n::get(l, k)); };
        auto j = [&](i18n::Key k) { return js(i18n::get(l, k)); };
        bool rtl = l == i18n::Lang::AR;
        std::string out = std::string("<!doctype html><html lang=\"") + i18n::code(l) + "\"" + (rtl ? " dir=\"rtl\"" : "") + "><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1,user-scalable=no\"><title>Tube360</title><style>";
        out += R"CSS(
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none}
body{margin:0;font-family:system-ui,sans-serif;background:#0b0b0e;color:#f5f5f7;display:flex;min-height:100vh;align-items:center;justify-content:center}
main{width:min(94vw,440px);padding:18px 0}h1{font-size:1.25rem;margin:0 0 .3rem}p{color:#a1a1aa;margin:0 0 .9rem;line-height:1.35;font-size:.95rem}
form{display:flex;gap:8px}
input{flex:1;min-width:0;font-size:1.15rem;padding:.9rem 1rem;border-radius:16px;border:2px solid #24242b;background:#18181d;color:#f5f5f7;outline:none;user-select:text;-webkit-user-select:text}
input:focus{border-color:#ff0f3c}
.send{font-size:1.05rem;padding:0 1.1rem;border:0;border-radius:16px;background:#ff0f3c;color:#fff;font-weight:600}
#s{min-height:1.4em;margin:.5rem 0 .2rem;text-align:center;color:#7ed957;font-size:.95rem}
.pad{position:relative;width:min(78vw,300px);aspect-ratio:1;margin:12px auto 0;border-radius:50%;
 background:radial-gradient(circle at 50% 40%,#2a2a33,#18181d 70%);box-shadow:0 10px 30px #0008,inset 0 0 0 2px #2c2c35}
.pad button{position:absolute;border:0;background:none;color:#e4e4e7;display:flex;align-items:center;justify-content:center;transition:transform .08s,color .08s}
.pad .a{width:34%;height:34%}.pad .a svg{width:42%;height:42%;fill:currentColor}
.u{top:2%;left:33%}.d{bottom:2%;left:33%}.l{left:2%;top:33%}.r{right:2%;top:33%}
.a.on{color:#ff0f3c;transform:scale(.88)}
.ok{width:38%;height:38%;left:31%;top:31%;border-radius:50%!important;background:#ff0f3c!important;color:#fff!important;font-size:1.3rem;font-weight:700;box-shadow:0 6px 18px #ff0f3c55}
.ok.on{transform:scale(.9);box-shadow:0 2px 8px #ff0f3c88}
.row{display:flex;justify-content:center;margin-top:18px}
.back{border:0;border-radius:999px;padding:.8rem 2.2rem;background:#24242b;color:#f5f5f7;font-size:1.05rem;font-weight:600}
.back.on{background:#3a3a44;transform:scale(.95)}
.media{display:flex;justify-content:center;gap:14px;margin-top:16px}
.media button{width:64px;height:64px;border:0;border-radius:50%;background:#24242b;color:#f5f5f7;display:flex;align-items:center;justify-content:center}
.media svg{width:28px;height:28px;fill:currentColor}.media .pp{background:#ff0f3c;color:#fff}
.media button.on{transform:scale(.9);background:#3a3a44}.media .pp.on{background:#d40c32}
)CSS";
        out += "</style></head><body><main><h1>" + t(i18n::Key::PhonePageTitle) + "</h1><p>" + t(i18n::Key::PhonePageHint) + "</p>"
            "<form id=\"f\"><input id=\"q\" type=\"search\" enterkeyhint=\"search\" autocomplete=\"off\" maxlength=\"200\">"
            "<button class=\"send\">" + t(i18n::Key::PhonePageSend) + "</button></form><div id=\"s\"></div>"
            "<div class=\"pad\">"
            "<button class=\"a u\" data-k=\"up\" data-r=\"1\" aria-label=\"up\"><svg viewBox=\"0 0 24 24\"><path d=\"M12 6l7 8H5z\"/></svg></button>"
            "<button class=\"a l\" data-k=\"left\" data-r=\"1\" aria-label=\"left\"><svg viewBox=\"0 0 24 24\"><path d=\"M6 12l8-7v14z\"/></svg></button>"
            "<button class=\"ok\" data-k=\"ok\">OK</button>"
            "<button class=\"a r\" data-k=\"right\" data-r=\"1\" aria-label=\"right\"><svg viewBox=\"0 0 24 24\"><path d=\"M18 12l-8 7V5z\"/></svg></button>"
            "<button class=\"a d\" data-k=\"down\" data-r=\"1\" aria-label=\"down\"><svg viewBox=\"0 0 24 24\"><path d=\"M12 18l-7-8h14z\"/></svg></button>"
            "</div><div class=\"row\"><button class=\"back\" data-k=\"back\">" + t(i18n::Key::PhonePageBack) + "</button></div>"
            "<div class=\"media\">"
            "<button class=\"vd\" data-k=\"voldown\" data-r=\"1\" aria-label=\"volume down\"><svg viewBox=\"0 0 24 24\"><path d=\"M4 9h4l5-4v14l-5-4H4zM15 11h6v2h-6z\"/></svg></button>"
            "<button class=\"pp\" data-k=\"playpause\" aria-label=\"play/pause\"><svg viewBox=\"0 0 24 24\"><path d=\"M5 5l8 7-8 7zM14 5h2v14h-2zM18 5h2v14h-2z\"/></svg></button>"
            "<button class=\"vu\" data-k=\"volup\" data-r=\"1\" aria-label=\"volume up\"><svg viewBox=\"0 0 24 24\"><path d=\"M4 9h4l5-4v14l-5-4H4zM17 8h2v3h3v2h-3v3h-2v-3h-3v-2h3z\"/></svg></button>"
            "</div>"
            "</main><script>";
        out += "var EXP='" + j(i18n::Key::PhonePageExpired) + "',ERR='" + j(i18n::Key::PhonePageError) + "',SENT='" + j(i18n::Key::PhonePageSent) + "';";
        out += R"JS(
var tok=new URLSearchParams(location.search).get('k')||'',q=document.getElementById('q'),s=document.getElementById('s');
function say(text,ok){s.style.color=ok?'#7ed957':'#ff5a52';s.textContent=text;}
function post(path,body){return fetch(path+'?k='+encodeURIComponent(tok),{method:'POST',headers:{'Content-Type':'text/plain;charset=utf-8'},body:body});}
document.getElementById('f').onsubmit=function(e){e.preventDefault();var v=q.value.trim();if(!v)return;say('\u2026',true);
 post('/q',v).then(function(r){if(r.ok){say(SENT,true);q.value='';q.blur();}else say(r.status==403?EXP:ERR,false);}).catch(function(){say(ERR,false);});};
function key(k){if(navigator.vibrate)navigator.vibrate(8);post('/k',k).then(function(r){if(r.status==403)say(EXP,false);}).catch(function(){say(ERR,false);});}
document.querySelectorAll('[data-k]').forEach(function(b){var wait,rep;
 function stop(){b.classList.remove('on');clearTimeout(wait);clearInterval(rep);}
 b.addEventListener('pointerdown',function(e){e.preventDefault();b.classList.add('on');key(b.dataset.k);
  if(b.dataset.r)wait=setTimeout(function(){rep=setInterval(function(){key(b.dataset.k);},130);},420);});
 ['pointerup','pointerleave','pointercancel'].forEach(function(ev){b.addEventListener(ev,stop);});
 b.addEventListener('contextmenu',function(e){e.preventDefault();});});
)JS";
        out += "</script></body></html>";
        return out;
    }

    static void sendAll(int fd, const std::string& data) {
        size_t sent = 0;
        while (sent < data.size()) { auto n = ::send(fd, data.data() + sent, data.size() - sent, 0); if (n <= 0) return; sent += size_t(n); }
    }
    static void reply(int fd, int code, const char* status, const char* type, const std::string& body) {
        sendAll(fd, "HTTP/1.1 " + std::to_string(code) + " " + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " +
            std::to_string(body.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body);
    }
    // Texto aceito: sem caracteres de controle, sem espaços nas pontas, até 200 bytes sem cortar UTF-8.
    static std::string clean(const std::string& raw) {
        std::string out;
        for (unsigned char c : raw) out += c < 0x20 || c == 0x7f ? ' ' : char(c);
        size_t a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
        out = a == std::string::npos ? std::string{} : out.substr(a, b - a + 1);
        if (out.size() > maxQuery) { size_t cut = maxQuery; while (cut && (static_cast<unsigned char>(out[cut]) & 0xc0) == 0x80) --cut; out.resize(cut); }
        return out;
    }

    void handle(int fd) {
        std::string req; char buf[2048];
        uint64_t deadline = SDL_GetTicks() + 3000;
        size_t headerEnd = std::string::npos, length = 0;
        while (SDL_GetTicks() < deadline && req.size() < 8192) {
            fd_set read; FD_ZERO(&read); FD_SET(fd, &read); timeval wait{0, 200000};
            if (::select(fd + 1, &read, nullptr, nullptr, &wait) <= 0) continue;
            auto n = ::recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            req.append(buf, size_t(n));
            if (headerEnd == std::string::npos && (headerEnd = req.find("\r\n\r\n")) != std::string::npos) {
                std::string lower = req.substr(0, headerEnd);
                for (auto& c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
                auto at = lower.find("\r\ncontent-length:");
                if (at != std::string::npos) length = std::strtoul(lower.c_str() + at + 17, nullptr, 10);
                if (length > 1024) { reply(fd, 413, "Payload Too Large", "text/plain", ""); return; }
            }
            if (headerEnd != std::string::npos && req.size() >= headerEnd + 4 + length) break;
        }
        if (headerEnd == std::string::npos) return;
        auto lineEnd = req.find("\r\n");
        std::string line = req.substr(0, lineEnd);
        auto sp1 = line.find(' '), sp2 = line.find(' ', sp1 + 1);
        if (sp1 == std::string::npos || sp2 == std::string::npos) { reply(fd, 400, "Bad Request", "text/plain", ""); return; }
        std::string method = line.substr(0, sp1), target = line.substr(sp1 + 1, sp2 - sp1 - 1);
        std::string path = target.substr(0, target.find('?'));
        auto keyAt = target.find("k=");
        std::string key = keyAt == std::string::npos ? std::string{} : target.substr(keyAt + 2, 6);
        if (method == "GET" && path == "/") { reply(fd, 200, "OK", "text/html; charset=utf-8", page()); return; }
        if (method == "POST" && path == "/q") {
            if (key != token) { reply(fd, 403, "Forbidden", "text/plain", "expired"); return; }
            auto text = clean(req.substr(headerEnd + 4, length));
            if (text.empty()) { reply(fd, 400, "Bad Request", "text/plain", "empty"); return; }
            SDL_LockMutex(mu); pending = text; SDL_UnlockMutex(mu);
            SDL_Log("busca-celular: texto recebido (%u bytes)", unsigned(text.size()));
            reply(fd, 200, "OK", "text/plain", "ok");
            return;
        }
        if (method == "POST" && path == "/k") {
            if (key != token) { reply(fd, 403, "Forbidden", "text/plain", "expired"); return; }
            std::string button = clean(req.substr(headerEnd + 4, length));
            static const char* const allowed[] = {"up", "down", "left", "right", "ok", "back", "playpause", "volup", "voldown"};
            bool known = false;
            for (const char* a : allowed) known = known || button == a;
            if (!known) { reply(fd, 400, "Bad Request", "text/plain", "key"); return; }
            SDL_LockMutex(mu); if (keys.size() < 32) keys.push_back(button); SDL_UnlockMutex(mu);
            reply(fd, 200, "OK", "text/plain", "ok");
            return;
        }
        reply(fd, 404, "Not Found", "text/plain", "");
    }

    void run() {
        while (!quit) {
            int fd = ::socket(AF_INET, SOCK_STREAM, 0), bound = 0;
            int yes = 1;
            if (fd >= 0) ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
            for (int p = basePort; fd >= 0 && !bound && p < basePort + 5; ++p) {
                sockaddr_in address{}; address.sin_family = AF_INET; address.sin_addr.s_addr = htonl(INADDR_ANY); address.sin_port = htons(uint16_t(p));
                if (::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 && ::listen(fd, 4) == 0) bound = p;
            }
            if (!bound) {
                if (fd >= 0) ::close(fd);
                SDL_Log("busca-celular: não foi possível abrir a porta %d-%d", basePort, basePort + 4);
                for (int i = 0; i < 100 && !quit; ++i) SDL_Delay(50);
                continue;
            }
            uint64_t addressAt = 0;
            while (!quit) {
                if (SDL_GetTicks() >= addressAt) {
                    auto current = localIp();
                    SDL_LockMutex(mu);
                    if (current != ip || port != bound) { ip = current; port = bound; ++revision; if (!ip.empty()) SDL_Log("busca-celular: http://%s:%d/?k=%s", ip.c_str(), port, token.c_str()); }
                    SDL_UnlockMutex(mu);
                    addressAt = SDL_GetTicks() + 3000;
                }
                fd_set read; FD_ZERO(&read); FD_SET(fd, &read); timeval wait{0, 200000};
                if (::select(fd + 1, &read, nullptr, nullptr, &wait) <= 0) continue;
                sockaddr_in sender{}; socklen_t size = sizeof(sender);
                int client = ::accept(fd, reinterpret_cast<sockaddr*>(&sender), &size);
                if (client >= 0) { handle(client); ::close(client); }
            }
            ::close(fd);
            SDL_LockMutex(mu); port = 0; ++revision; SDL_UnlockMutex(mu);
        }
    }
};
