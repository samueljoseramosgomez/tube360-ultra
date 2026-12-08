#pragma once
// Cliente do ranking compartilhado entre todos os consoles (servidor em server/rank, Cloudflare Worker + D1).
// Um único hilo de rede com prioridade baixa: envia a EXP do jogador e busca a tabela semanal / o top global.
// Texto simples em vez de JSON (o Xenon analisa linhas com tabulação sem custo).
//
// Onde fica o servidor: rank-url.txt ao lado do app (testes) ou updates/rank-url.txt no GitHub do Tube360 Ultra,
// para trocar de servidor sem lançar outra versão. Sem endereço, o ranking mostra "aún no está disponible".
#include <SDL3/SDL.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "yt/client.hpp"
#include "yt/thread.hpp"

namespace rank {
using std::string;
enum State { IDLE, LOADING, READY, OFFLINE, NO_SERVER };
enum BoardId { WEEK, GLOBAL, BOARD_COUNT };
struct Row { int rank = 0; string name; int level = 0, score = 0, streak = 0; bool me = false; int frame = 0, title = 0; };
struct Board { State state = IDLE; std::vector<Row> rows; int players = 0, myRank = 0, myScore = 0; uint64_t at = 0; };
struct Snapshot { string uid, key, name; int xp = 0, level = 1, streak = 0, week = 0, weekXp = 0, frame = 0, title = 0; string version; };

inline string urlEncode(const string& s) {
    static const char* hex = "0123456789ABCDEF";
    string r;
    for (unsigned char c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') r += char(c);
        else { r += '%'; r += hex[c >> 4]; r += hex[c & 15]; }
    }
    return r;
}
inline std::vector<string> split(const string& s, char sep) {
    std::vector<string> out; size_t at = 0;
    while (at <= s.size()) { size_t e = s.find(sep, at); if (e == string::npos) e = s.size(); out.push_back(s.substr(at, e - at)); at = e + 1; }
    return out;
}
// Resposta de /v1/top: "#\tjogadores\tminha posição\tminha pontuação" e depois "posição\tnome\tnível\tpontos\tracha\teu".
inline bool parseBoard(const string& body, Board& b) {
    b.rows.clear(); b.players = b.myRank = b.myScore = 0;
    bool header = false;
    for (const string& raw : split(body, '\n')) {
        string line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto f = split(line, '\t');
        if (f[0] == "#" && f.size() >= 4) { header = true; b.players = std::atoi(f[1].c_str()); b.myRank = std::atoi(f[2].c_str()); b.myScore = std::atoi(f[3].c_str()); continue; }
        if (f.size() < 6 || b.rows.size() >= 20) continue;
        Row r; r.rank = std::atoi(f[0].c_str()); r.name = f[1].substr(0, 40); r.level = std::atoi(f[2].c_str());
        r.score = std::atoi(f[3].c_str()); r.streak = std::atoi(f[4].c_str()); r.me = f[5] == "1";
        if (f.size() >= 8) { r.frame = std::atoi(f[6].c_str()); r.title = std::atoi(f[7].c_str()); }  // marco e título (5.1)
        if (r.rank > 0) b.rows.push_back(r);
    }
    return header;
}

struct Client {
    string dir, uid;
    std::atomic_bool stop{false};
    SDL_Mutex* mu = nullptr;
    SDL_Thread* thread = nullptr;
    // Protegidos por mu
    string base;              // https://.../ (com barra no fim); vazio = sem servidor
    bool resolved = false;    // já procurou o endereço
    uint64_t resolvedAt = 0;
    Board boards[BOARD_COUNT];
    bool want[BOARD_COUNT] = {};
    bool wantSubmit = false; Snapshot pending;
    int sentXp = -1;          // última EXP aceita pelo servidor

    void start(const string& directory, const string& id) {
        dir = directory; uid = id;
        mu = SDL_CreateMutex();
        thread = yt::worker(run, "ranking", this);
        if (!thread) LOG("ranking: sem hilo de rede");
    }
    // Fecha antes do SDL_Quit (o curl cancela pela flag stop).
    void shutdown() {
        stop = true;
        if (thread) { SDL_WaitThread(thread, nullptr); thread = nullptr; }
        if (mu) { SDL_DestroyMutex(mu); mu = nullptr; }
    }
    ~Client() { shutdown(); }
    void lock() { if (mu) SDL_LockMutex(mu); }
    void unlock() { if (mu) SDL_UnlockMutex(mu); }

    // Pede a tabela; se a última tem menos de 60 s, fica com ela.
    void request(BoardId b, bool force = false) {
        lock();
        uint64_t now = SDL_GetTicks();
        if (force || boards[b].state == IDLE || boards[b].state == OFFLINE || boards[b].state == NO_SERVER || now - boards[b].at > 60000) {
            want[b] = true; if (boards[b].state != READY) boards[b].state = LOADING;
        }
        unlock();
    }
    void submit(const Snapshot& s) { lock(); pending = s; wantSubmit = true; unlock(); }
    // Outra conta: outro jogador. Esquece as tabelas (o "você" mudou) e o envio pendente.
    void setUid(const string& id) {
        lock();
        if (uid != id) { uid = id; wantSubmit = false; sentXp = -1; for (auto& bd : boards) bd = Board{}; }
        unlock();
    }
    Board board(BoardId b) { lock(); Board copy = boards[b]; unlock(); return copy; }
    int accepted() { lock(); int v = sentXp; unlock(); return v; }

    static int run(void* data) { static_cast<Client*>(data)->loop(); return 0; }

    string trim(string s) {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
        size_t a = 0; while (a < s.size() && (s[a] == ' ' || s[a] == '\xef' || s[a] == '\xbb' || s[a] == '\xbf')) ++a;
        s = s.substr(a);
        if (s.compare(0, 8, "https://") != 0 || s.size() > 200 || s.find_first_of(" \t\"'<>") != string::npos) return "";
        if (s.back() != '/') s += '/';
        return s;
    }
    // Endereço do servidor: arquivo local primeiro, depois o GitHub. Tenta de novo a cada 10 min se não achou.
    string resolve(yt::Transport& net) {
        lock(); bool done = resolved && (!base.empty() || SDL_GetTicks() - resolvedAt < 600000); string b = base; unlock();
        if (done) return b;
        string found;
        if (FILE* f = std::fopen((dir + "rank-url.txt").c_str(), "r")) {
            char line[256] = {}; if (std::fgets(line, sizeof(line), f)) found = trim(line); std::fclose(f);
        }
        if (found.empty() && !std::getenv("XT_RANK_OFFLINE")) {
            yt::Request r; r.url = "https://raw.githubusercontent.com/samueljoseramosgomez/tube360-ultra/main/updates/rank-url.txt";
            r.publicCa = true; r.maxBytes = 1024; r.timeoutMs = 15000; r.connectTimeoutMs = 8000;
            auto res = net.send(r);
            if (res.status == 200) found = trim(res.body);
            LOG("ranking: endereco %s (http %ld)", found.empty() ? "nenhum" : "encontrado", res.status);
        }
        lock(); base = found; resolved = true; resolvedAt = SDL_GetTicks(); unlock();
        return found;
    }
    void loop() {
        std::unique_ptr<yt::Transport> net = yt::https(&stop);
        while (!stop) {
            SDL_Delay(150);
            lock();
            bool doSubmit = wantSubmit; Snapshot s = pending; wantSubmit = false;
            int which = want[WEEK] ? WEEK : want[GLOBAL] ? GLOBAL : -1;
            if (which >= 0) want[which] = false;
            unlock();
            if (!doSubmit && which < 0) continue;
            string b = resolve(*net);
#ifndef __XSDK__
            const char* fakeBoard = std::getenv("XT_RANK_BOARD");  // testes no PC: tabela lida de um arquivo
            if (fakeBoard) { b = "https://test.invalid/"; doSubmit = false; }
#endif
            if (b.empty()) {
                lock(); for (auto& bd : boards) if (bd.state == LOADING) { bd.state = NO_SERVER; bd.at = SDL_GetTicks(); } unlock();
                continue;
            }
            if (doSubmit) {
                yt::Request r; r.url = b + "v1/submit"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 4096;
                r.body = "uid=" + urlEncode(s.uid) + "&key=" + urlEncode(s.key) + "&name=" + urlEncode(s.name) +
                         "&xp=" + std::to_string(s.xp) + "&level=" + std::to_string(s.level) + "&streak=" + std::to_string(s.streak) +
                         "&week=" + std::to_string(s.week) + "&wxp=" + std::to_string(s.weekXp) + "&frame=" + std::to_string(s.frame) +
                         "&title=" + std::to_string(s.title) + "&v=" + urlEncode(s.version);
                auto res = net->send(r);
                if (res.status == 200 && res.body.compare(0, 2, "ok") == 0) { lock(); sentXp = s.xp; unlock(); }
                LOG("ranking: envio http %ld %s", res.status, res.body.substr(0, 40).c_str());
            }
            if (which >= 0) {
                yt::Request r; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 16384;
                lock(); const string me = uid; unlock();
                r.url = b + "v1/top?b=" + (which == WEEK ? "week" : "all") + "&uid=" + urlEncode(me) + "&n=10";
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) {
                    if (FILE* f = std::fopen(fakeBoard, "rb")) { char buf[4096]; size_t n; while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) res.body.append(buf, n); std::fclose(f); res.status = 200; }
                } else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                Board got; bool ok = res.status == 200 && parseBoard(res.body, got);
                lock();
                if (ok) { got.state = READY; got.at = SDL_GetTicks(); boards[which] = got; }
                else { boards[which].state = boards[which].rows.empty() ? OFFLINE : READY; boards[which].at = SDL_GetTicks(); }
                unlock();
                LOG("ranking: tabela %s http %ld linhas %zu", which == WEEK ? "semana" : "global", res.status, got.rows.size());
            }
        }
    }
};
}  // namespace rank
