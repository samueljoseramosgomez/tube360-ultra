#pragma once
// Cliente do ranking compartilhado entre todos os consoles (servidor em server/rank, Cloudflare Worker + D1).
// Um único hilo de rede com prioridade baixa: envia a EXP do jogador e busca a tabela semanal / o top global.
// Texto simples em vez de JSON (o Xenon analisa linhas com tabulação sem custo).
//
// Onde fica o servidor: rank-url.txt ao lado do app (testes) ou updates/rank-url.txt no GitHub do Tube360 Ultra,
// para trocar de servidor sem lançar outra versão. Sem endereço, o ranking mostra "aún no está disponible".
#include <SDL3/SDL.h>
#include <cctype>
#include <algorithm>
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
enum BoardId { WEEK, GLOBAL, LEAGUE, FRIENDS, BOARD_COUNT };  // FRIENDS: eu e meus amigos pela EXP da semana (7.2.0)  // LEAGUE: meu grupo da liga (servidor 5.4)
struct Row { int rank = 0; string name; int level = 0, score = 0, streak = 0; bool me = false; int frame = 0, title = 0;
             int id = 0, hearts = 0, videos = 0, minutes = 0, best = 0, act = 0; uint64_t ach = 0; };  // perfil (servidor 5.5.1; id 0 = sem perfil)
struct Board { State state = IDLE; std::vector<Row> rows; int players = 0, myRank = 0, myScore = 0; uint64_t at = 0;
               int league = -1, promote = 0, demote = 0, result = 0; };  // liga: -1 = servidor sem ligas
struct Snapshot { string uid, key, name; int xp = 0, level = 1, streak = 0, week = 0, weekXp = 0, frame = 0, title = 0; string version;
                  int videos = 0, minutes = 0, best = 0, act = 0; uint64_t ach = 0;
                  bool linked = false; int pver = 0; string prog; };  // Xbox vinculadas (5.6): versão que tem e progresso se mudou
struct Joined { string uid, key, name, prog; int ver = 0; };   // resposta de /v1/join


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
    b.rows.clear(); b.players = b.myRank = b.myScore = 0; b.league = -1; b.promote = b.demote = b.result = 0;
    bool header = false;
    for (const string& raw : split(body, '\n')) {
        string line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto f = split(line, '\t');
        if (f[0] == "#" && f.size() >= 4) {
            header = true; b.players = std::atoi(f[1].c_str()); b.myRank = std::atoi(f[2].c_str()); b.myScore = std::atoi(f[3].c_str());
            if (f.size() >= 8) {  // liga: "#\tjogadores\tposição\tpontos\tliga\tsobem\tdescem\tresultado"
                b.league = std::clamp(std::atoi(f[4].c_str()), 0, 4); b.promote = std::max(0, std::atoi(f[5].c_str()));
                b.demote = std::max(0, std::atoi(f[6].c_str())); b.result = std::clamp(std::atoi(f[7].c_str()), -1, 1);
            }
            continue;
        }
        if (f.size() < 6 || b.rows.size() >= 20) continue;
        Row r; r.rank = std::atoi(f[0].c_str()); r.name = f[1].substr(0, 40); r.level = std::atoi(f[2].c_str());
        r.score = std::atoi(f[3].c_str()); r.streak = std::atoi(f[4].c_str()); r.me = f[5] == "1";
        if (f.size() >= 8) { r.frame = std::atoi(f[6].c_str()); r.title = std::atoi(f[7].c_str()); }  // marco e título (5.1)
        if (f.size() >= 15) {  // perfil (5.5.1): id, corações, vídeos, minutos, melhor sequência, conquistas, dias ativos
            r.id = std::max(0, std::atoi(f[8].c_str())); r.hearts = std::max(0, std::atoi(f[9].c_str()));
            r.videos = std::max(0, std::atoi(f[10].c_str())); r.minutes = std::max(0, std::atoi(f[11].c_str()));
            r.best = std::max(0, std::atoi(f[12].c_str())); r.ach = uint32_t(std::strtoul(f[13].c_str(), nullptr, 10)); r.act = std::atoi(f[14].c_str()) & 127;
            if (f.size() >= 16) r.ach |= uint64_t(std::strtoul(f[15].c_str(), nullptr, 10)) << 27;  // logros da 5.7.1
        }
        if (r.rank > 0) b.rows.push_back(r);
    }
    return header;
}
// Amigos e duelos (servidor 7.2.0). away = dias sem se conectar; duelo: kind 0 EXP ganha, 1 sequência.
struct Friend { int id = 0; string name; int level = 1, streak = 0, frame = 0, title = 0, away = 0, wxp = 0; };  // wxp: EXP desta semana
struct FriendReq { int id = 0; string name; int level = 1; };
struct Duel { int id = 0, friendId = 0, kind = 0, secs = 0, mine = 0, theirs = 0, result = 0; bool done = false; };
// Aviso: 1 pediram amizade, 2 aceitaram, 3 me desafiaram (val = tipo), 4 duelo acabou (val = tipo * 10 + resultado + 1).
// 5 recomendou um vídeo, 6 reagiu (val = 0 fogo, 1 coração, 2 estrela, 3 GG).
struct FriendEvent { int64_t t = 0; int kind = 0, id = 0, val = 0; string name; };
// Vídeo recomendado por um amigo (últimos 14 dias).
struct FriendShare { int64_t t = 0; int from = 0; string name, video, title; };
struct Friends { State state = IDLE; std::vector<Friend> list; std::vector<FriendReq> reqs; std::vector<int> pending; std::vector<Duel> duels; std::vector<int> blocked; std::vector<FriendEvent> events;
                 std::vector<FriendShare> shares; bool noReq = false; int wins = 0, myWxp = 0; uint64_t at = 0; };
inline bool parseFriends(const string& body, Friends& fr) {
    fr.list.clear(); fr.reqs.clear(); fr.pending.clear(); fr.duels.clear(); fr.blocked.clear(); fr.events.clear(); fr.shares.clear(); fr.noReq = false; fr.wins = 0; fr.myWxp = 0;
    bool header = false;
    for (const string& raw : split(body, '\n')) {
        string line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto f = split(line, '\t');
        auto n = [&](size_t i) { return i < f.size() ? std::atoi(f[i].c_str()) : 0; };
        if (f[0] == "#") { header = true; fr.noReq = n(3) == 1; fr.wins = std::max(0, n(4)); fr.myWxp = std::max(0, n(5)); }
        else if (f[0] == "S" && f.size() >= 6 && fr.shares.size() < 20) {
            FriendShare s; s.t = std::strtoll(f[1].c_str(), nullptr, 10); s.from = n(2); s.name = f[3].substr(0, 40); s.video = f[4]; s.title = f[5].substr(0, 100);
            bool okId = s.video.size() == 11; for (char c : s.video) okId = okId && (std::isalnum((unsigned char)c) || c == '-' || c == '_');
            if (okId && s.t > 0) fr.shares.push_back(s);
        }
        else if (f[0] == "B" && f.size() >= 2 && fr.blocked.size() < 200) { if (n(1) > 0) fr.blocked.push_back(n(1)); }
        else if (f[0] == "E" && f.size() >= 6 && fr.events.size() < 20) {
            FriendEvent e; e.t = std::strtoll(f[1].c_str(), nullptr, 10); e.kind = n(2); e.id = n(3); e.name = f[4].substr(0, 40); e.val = n(5);
            if (e.t > 0 && e.kind >= 1 && e.kind <= 6) fr.events.push_back(e);
        }
        else if (f[0] == "F" && f.size() >= 8 && fr.list.size() < 60) {
            Friend x; x.id = n(1); x.name = f[2].substr(0, 40); x.level = std::max(1, n(3)); x.streak = std::max(0, n(4));
            x.frame = n(5); x.title = n(6); x.away = std::max(0, n(7)); x.wxp = std::max(0, n(8)); if (x.id > 0) fr.list.push_back(x);
        } else if (f[0] == "R" && f.size() >= 4 && fr.reqs.size() < 20) {
            FriendReq r; r.id = n(1); r.name = f[2].substr(0, 40); r.level = std::max(1, n(3)); if (r.id > 0) fr.reqs.push_back(r);
        } else if (f[0] == "P" && f.size() >= 2 && fr.pending.size() < 60) { if (n(1) > 0) fr.pending.push_back(n(1)); }
        else if (f[0] == "D" && f.size() >= 9 && fr.duels.size() < 60) {
            Duel d; d.id = n(1); d.friendId = n(2); d.kind = std::clamp(n(3), 0, 1); d.secs = std::max(0, n(4));
            d.mine = std::max(0, n(5)); d.theirs = std::max(0, n(6)); d.done = n(7) == 1; d.result = std::clamp(n(8), -1, 1);
            fr.duels.push_back(d);
        }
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
    // Convites. Resposta do envio: EXP de presente total, amigos convidados, se já foi convidado (-1 = sem resposta nova).
    int gotBonus = -1, gotFriends = 0; bool gotReferred = false;
    // Usar o código de um amigo: estado, motivo do erro ("bad_code", "not_found"...), EXP total e nome de quem convidou.
    bool wantRefer = false; string referUid, referKey, referCode;
    State referState = IDLE; string referError, referName; int referBonus = 0;
    // Corações: total recebido e EXP de corações (resposta do envio; -1 = sem resposta nova); envio de um coração.
    int gotHearts = -1, gotHeartXp = 0;
    bool wantHeart = false; string heartUid, heartKey; int heartTo = 0;
    State heartState = IDLE; string heartError; int heartCount = 0, heartFor = 0;
    // Xbox vinculadas: resposta da sincronização; pedidos de código (esta Xbox) e de uso de código (a outra).
    bool gotSync = false; int gotSyncVer = 0; string gotSyncBlob, gotSyncSent;
    bool wantLink = false; string linkUid, linkKey, linkProg; State linkState = IDLE; string linkCode, linkError, linkSent; int linkVer = 0, linkSecs = 0;
    bool wantJoin = false; string joinCode, joinUid, joinKey; State joinState = IDLE; string joinError; Joined joined;
    // Amigos: lista (com solicitações e duelos) e uma ação por vez (op = req|accept|decline|remove|xp|streak).
    bool wantFriends = false; string frUid, frKey; Friends fr; int64_t frSince = 0;
    bool wantPing = false; string pingBody;
    bool wantAct = false; string actOp, actExtra; int actTo = 0; State actState = IDLE; string actResult, actError; int actFor = 0; string actDid;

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
    void refer(const string& id, const string& key, const string& code) {
        lock(); referUid = id; referKey = key; referCode = code; wantRefer = true; referState = LOADING; referError.clear(); unlock();
    }
    State referStatus(string* err = nullptr, string* name = nullptr, int* bonus = nullptr) {
        lock(); State st = referState; if (err) *err = referError; if (name) *name = referName; if (bonus) *bonus = referBonus; unlock();
        return st;
    }
    // Presente novo desde a última chamada? (total, amigos, já convidado)
    bool takeBonus(int& total, int& friends, bool& referred) {
        lock(); bool got = gotBonus >= 0; if (got) { total = gotBonus; friends = gotFriends; referred = gotReferred; gotBonus = -1; } unlock();
        return got;
    }
    bool takeHearts(int& hearts, int& xp) {
        lock(); bool got = gotHearts >= 0; if (got) { hearts = gotHearts; xp = gotHeartXp; gotHearts = -1; } unlock();
        return got;
    }
    void heart(const string& id, const string& key, int to) {
        lock(); heartUid = id; heartKey = key; heartTo = to; wantHeart = true; heartState = LOADING; heartError.clear(); heartFor = to; unlock();
    }
    State heartStatus(int& forId, int& count, string& err) {
        lock(); State st = heartState; forId = heartFor; count = heartCount; err = heartError; unlock();
        return st;
    }
    bool takeSync(int& ver, string& blob, string& sent) {
        lock(); bool got = gotSync; if (got) { ver = gotSyncVer; blob = gotSyncBlob; sent = gotSyncSent; gotSync = false; } unlock();
        return got;
    }
    void linkNew(const string& id, const string& k, const string& prog) {
        lock(); linkUid = id; linkKey = k; linkProg = prog; wantLink = true; linkState = LOADING; linkError.clear(); linkCode.clear(); unlock();
    }
    State linkStatus(string& code, int& ver, int& secs, string& sent, string& err) {
        lock(); State st = linkState; code = linkCode; ver = linkVer; secs = linkSecs; sent = linkSent; err = linkError; unlock();
        return st;
    }
    void join(const string& code, const string& id, const string& k) {
        lock(); joinCode = code; joinUid = id; joinKey = k; wantJoin = true; joinState = LOADING; joinError.clear(); unlock();
    }
    State joinStatus(Joined& j, string& err) { lock(); State st = joinState; j = joined; err = joinError; unlock(); return st; }
    void requestFriends(const string& id, const string& k, bool force = false, int64_t since = -1) {
        lock();
        frUid = id; frKey = k; if (since >= 0) frSince = since;
        if (force || fr.state == IDLE || fr.state == OFFLINE || fr.state == NO_SERVER || SDL_GetTicks() - fr.at > 60000) {
            wantFriends = true; if (fr.state != READY) fr.state = LOADING;
        }
        unlock();
    }
    Friends friendsData() { lock(); Friends c = fr; unlock(); return c; }
    // op: "req", "accept", "decline", "remove" (amizade) ou "xp", "streak" (desafiar para um duelo)
    // "share" (extra: &v=&title=) e "react" (extra: &r=0..3) vão para /v1/share e /v1/react.
    void friendAct(const string& id, const string& k, const string& op, int to, const string& extra = "") {
        lock(); frUid = id; frKey = k; actOp = op; actExtra = extra; actTo = to; wantAct = true; actState = LOADING; actError.clear(); actResult.clear(); actFor = to; actDid = op; unlock();
    }
    State actStatus(string& op, int& forId, string& result, string& err) {
        lock(); State st = actState; op = actDid; forId = actFor; result = actResult; err = actError; unlock(); return st;
    }
    // Conteo anônimo: uma vez por abertura (só se o usuário não desligou).
    void ping(const string& inst, const string& version, bool signedIn) {
        lock(); pingBody = "inst=" + urlEncode(inst) + "&v=" + urlEncode(version) + "&s=" + (signedIn ? "1" : "0"); wantPing = true; unlock();
    }
    void actSeen() { lock(); if (actState != LOADING) actState = IDLE; unlock(); }
    void heartSeen() { lock(); if (heartState != LOADING) heartState = IDLE; unlock(); }
    // Outra conta: outro jogador. Esquece as tabelas (o "você" mudou) e o envio pendente.
    void setUid(const string& id) {
        lock();
        if (uid != id) { uid = id; wantSubmit = false; wantRefer = false; wantHeart = false; wantLink = wantJoin = false; wantFriends = wantAct = false; fr = Friends{}; actState = IDLE; gotSync = false; sentXp = -1; gotBonus = -1; gotHearts = -1; referState = heartState = linkState = joinState = IDLE; for (auto& bd : boards) bd = Board{}; }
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
            // 7.2.0: o segundo é o nome futuro do repositório (se for renomeado).
            long status = 0;
            for (const char* repo : {"tube360-ultra", "replay360-ultra"}) {
                yt::Request r; r.url = string("https://raw.githubusercontent.com/samueljoseramosgomez/") + repo + "/main/updates/rank-url.txt";
                r.publicCa = true; r.maxBytes = 1024; r.timeoutMs = 15000; r.connectTimeoutMs = 8000;
                auto res = net.send(r); status = res.status;
                if (res.status == 200) found = trim(res.body);
                if (!found.empty() || stop) break;
            }
            LOG("ranking: endereco %s (http %ld)", found.empty() ? "nenhum" : "encontrado", status);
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
            bool doRefer = wantRefer; string rUid = referUid, rKey = referKey, rCode = referCode; wantRefer = false;
            bool doHeart = wantHeart; string hUid = heartUid, hKey = heartKey; int hTo = heartTo; wantHeart = false;
            bool doLink = wantLink; string lUid = linkUid, lKey = linkKey, lProg = linkProg; wantLink = false;
            bool doJoin = wantJoin; string jCode = joinCode, jUid = joinUid, jKey = joinKey; wantJoin = false;
            bool doAct = wantAct; string aOp = actOp, aExtra = actExtra; int aTo = actTo; wantAct = false;
            bool doFriends = wantFriends || doAct; string fUid = frUid, fKey = frKey; const int64_t fSince = frSince; wantFriends = false;
            bool doPing = wantPing; string pBody = pingBody; wantPing = false;
            int which = want[WEEK] ? WEEK : want[GLOBAL] ? GLOBAL : want[LEAGUE] ? LEAGUE : want[FRIENDS] ? FRIENDS : -1;
            if (which >= 0) want[which] = false;
            unlock();
            if (!doSubmit && !doRefer && !doHeart && !doLink && !doJoin && !doFriends && !doPing && which < 0) continue;
            string b = resolve(*net);
#ifndef __XSDK__
            // Testes no PC: tabela lida de um arquivo; respostas de envio e de convite pelo ambiente.
            const char* fakeBoard = std::getenv("XT_RANK_BOARD");
            if (fakeBoard) b = "https://test.invalid/";
#endif
            if (b.empty()) {
                lock(); for (auto& bd : boards) if (bd.state == LOADING) { bd.state = NO_SERVER; bd.at = SDL_GetTicks(); }
                if (doRefer) { referState = NO_SERVER; referError = "offline"; }
                if (doHeart) { heartState = NO_SERVER; heartError = "offline"; }
                if (doLink) { linkState = NO_SERVER; linkError = "offline"; }
                if (doJoin) { joinState = NO_SERVER; joinError = "offline"; }
                if (doAct) { actState = NO_SERVER; actError = "offline"; }
                if (doFriends && fr.state == LOADING) { fr.state = NO_SERVER; fr.at = SDL_GetTicks(); }
                unlock();
                continue;
            }
            if (doSubmit) {
                yt::Request r; r.url = b + "v1/submit"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 4096;
                r.body = "uid=" + urlEncode(s.uid) + "&key=" + urlEncode(s.key) + "&name=" + urlEncode(s.name) +
                         "&xp=" + std::to_string(s.xp) + "&level=" + std::to_string(s.level) + "&streak=" + std::to_string(s.streak) +
                         "&week=" + std::to_string(s.week) + "&wxp=" + std::to_string(s.weekXp) + "&frame=" + std::to_string(s.frame) +
                         "&title=" + std::to_string(s.title) + "&v=" + urlEncode(s.version) +
                         "&videos=" + std::to_string(s.videos) + "&minutes=" + std::to_string(s.minutes) + "&best=" + std::to_string(s.best) +
                         "&ach=" + std::to_string(unsigned(s.ach & ((uint64_t(1) << 27) - 1))) + "&ach2=" + std::to_string(unsigned(s.ach >> 27)) +
                         "&act=" + std::to_string(s.act);
                if (s.linked) { r.body += "&pv=" + std::to_string(s.pver); if (!s.prog.empty()) r.body += "&prog=" + urlEncode(s.prog); }
                r.maxBytes = 16384;
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) { if (const char* fs = std::getenv("XT_RANK_SUBMIT")) { res.status = 200; res.body = fs; for (char& c : res.body) if (c == '|') c = '\t'; } }
                else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                if (res.status == 200 && res.body.compare(0, 2, "ok") == 0) {
                    // Primeira linha: campos; depois dela, só para Xbox vinculadas, o progresso mais novo do servidor.
                    const size_t nl = res.body.find('\n');
                    auto f = split(res.body.substr(0, nl), '\t');
                    lock(); sentXp = s.xp;
                    if (f.size() >= 6 && s.uid == uid) { gotBonus = std::max(0, std::atoi(f[3].c_str())); gotFriends = std::atoi(f[4].c_str()); gotReferred = f[5].compare(0, 1, "1") == 0; }
                    if (f.size() >= 8 && s.uid == uid) { gotHearts = std::max(0, std::atoi(f[6].c_str())); gotHeartXp = std::max(0, std::atoi(f[7].c_str())); }
                    if (s.linked && f.size() >= 9 && s.uid == uid) {
                        gotSync = true; gotSyncVer = std::max(0, std::atoi(f[8].c_str())); gotSyncSent = s.prog;
                        gotSyncBlob = nl == string::npos ? string() : res.body.substr(nl + 1);
                    }
                    unlock();
                }
                LOG("ranking: envio http %ld %s", res.status, res.body.substr(0, 40).c_str());
            }
            if (doLink) {
                yt::Request r; r.url = b + "v1/link"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 1024;
                r.body = "uid=" + urlEncode(lUid) + "&key=" + urlEncode(lKey) + "&prog=" + urlEncode(lProg);
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) { if (const char* fl = std::getenv("XT_RANK_LINK")) { res.status = 200; res.body = fl; for (char& c : res.body) if (c == '|') c = '\t'; } }
                else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                string body = res.body; while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) body.pop_back();
                auto f = split(body, '\t');
                lock();
                if (lUid != uid) {}
                else if (res.status == 200 && f.size() >= 4 && f[0] == "ok") {
                    linkState = READY; linkCode = f[1].substr(0, 8); linkVer = std::max(0, std::atoi(f[2].c_str())); linkSecs = std::max(0, std::atoi(f[3].c_str())); linkSent = lProg;
                } else { linkState = OFFLINE; linkError = f.size() >= 2 && f[0] == "err" ? f[1] : string("offline"); }
                unlock();
                LOG("ranking: vincular http %ld %s", res.status, f.empty() ? "" : f[0].c_str());
            }
            if (doJoin) {
                yt::Request r; r.url = b + "v1/join"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 16384;
                r.body = "code=" + urlEncode(jCode) + "&uid=" + urlEncode(jUid) + "&key=" + urlEncode(jKey);
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) {
                    if (const char* fj = std::getenv("XT_RANK_JOIN")) if (FILE* ff = std::fopen(fj, "rb")) { char buf[4096]; size_t n; while ((n = std::fread(buf, 1, sizeof buf, ff)) > 0) res.body.append(buf, n); std::fclose(ff); res.status = 200; }
                } else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                const size_t nl = res.body.find('\n');
                auto f = split(res.body.substr(0, nl), '\t');
                lock();
                if (jUid != uid) {}
                else if (res.status == 200 && f.size() >= 5 && f[0] == "ok" && f[1].size() == 16 && f[2].size() == 32 && nl != string::npos) {
                    joinState = READY; joined.uid = f[1]; joined.key = f[2]; joined.ver = std::max(0, std::atoi(f[3].c_str()));
                    joined.name = f[4].substr(0, 40); joined.prog = res.body.substr(nl + 1);
                } else { joinState = OFFLINE; joinError = f.size() >= 2 && f[0] == "err" ? f[1] : string("offline"); }
                unlock();
                LOG("ranking: usar codigo http %ld %s", res.status, f.empty() ? "" : f[0].c_str());
            }
            if (doRefer) {
                yt::Request r; r.url = b + "v1/refer"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 1024;
                r.body = "uid=" + urlEncode(rUid) + "&key=" + urlEncode(rKey) + "&code=" + urlEncode(rCode);
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) { if (const char* fr = std::getenv("XT_RANK_REFER")) { res.status = 200; res.body = fr; for (char& c : res.body) if (c == '|') c = '\t'; } }
                else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                string body = res.body; while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) body.pop_back();
                auto f = split(body, '\t');
                lock();
                if (rUid != uid) {}  // trocou de conta no meio: descarta
                else if (res.status == 200 && f.size() >= 3 && f[0] == "ok") {
                    referState = READY; referBonus = std::max(0, std::atoi(f[1].c_str())); referName = f[2].substr(0, 40);
                } else { referState = OFFLINE; referError = f.size() >= 2 && f[0] == "err" ? f[1] : string("offline"); }
                unlock();
                LOG("ranking: convite http %ld %s", res.status, body.substr(0, 20).c_str());
            }
            if (doHeart) {
                yt::Request r; r.url = b + "v1/heart"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 1024;
                r.body = "uid=" + urlEncode(hUid) + "&key=" + urlEncode(hKey) + "&to=" + std::to_string(hTo);
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) { if (const char* fh = std::getenv("XT_RANK_HEART")) { res.status = 200; res.body = fh; for (char& c : res.body) if (c == '|') c = '\t'; } }
                else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                string body = res.body; while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) body.pop_back();
                auto f = split(body, '\t');
                lock();
                if (hUid != uid) {}  // trocou de conta no meio: descarta
                else if (res.status == 200 && f.size() >= 2 && f[0] == "ok") { heartState = READY; heartCount = std::max(0, std::atoi(f[1].c_str())); }
                else { heartState = OFFLINE; heartError = f.size() >= 2 && f[0] == "err" ? f[1] : string("offline"); }
                unlock();
                LOG("ranking: coracao http %ld %s", res.status, body.substr(0, 20).c_str());
            }
            if (doAct) {
                const bool isDuel = aOp == "xp" || aOp == "streak", direct = aOp == "share" || aOp == "react";
                yt::Request r; r.url = b + (isDuel ? "v1/duel" : direct ? "v1/" + aOp : "v1/friend"); r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 1024;
                r.body = "uid=" + urlEncode(fUid) + "&key=" + urlEncode(fKey) + "&to=" + std::to_string(aTo) + (direct ? aExtra : (isDuel ? "&kind=" : "&op=") + urlEncode(aOp));
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) { if (const char* fa = std::getenv("XT_RANK_FRIEND")) { res.status = 200; res.body = fa; for (char& c : res.body) if (c == '|') c = '\t'; } }
                else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                string body = res.body; while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) body.pop_back();
                auto f = split(body, '\t');
                lock();
                if (fUid != uid) {}
                else if (res.status == 200 && f.size() >= 2 && f[0] == "ok") { actState = READY; actResult = f[1]; }
                else { actState = OFFLINE; actError = f.size() >= 2 && f[0] == "err" ? f[1] : string("offline"); }
                unlock();
                LOG("ranking: amigos %s http %ld %s", aOp.c_str(), res.status, body.substr(0, 20).c_str());
            }
            if (doFriends && !fUid.empty()) {
                yt::Request r; r.url = b + "v1/friends"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 32768;
                r.body = "uid=" + urlEncode(fUid) + "&key=" + urlEncode(fKey) + "&since=" + std::to_string(fSince);
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) {
                    if (const char* ff = std::getenv("XT_RANK_FRIENDS")) if (FILE* fl = std::fopen(ff, "rb")) { char buf[4096]; size_t n; while ((n = std::fread(buf, 1, sizeof buf, fl)) > 0) res.body.append(buf, n); std::fclose(fl); res.status = 200; }
                } else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                Friends got; const bool ok = res.status == 200 && parseFriends(res.body, got);
                lock();
                if (fUid != uid) {}
                else if (ok) { got.state = READY; got.at = SDL_GetTicks(); fr = got; }
                else { fr.state = fr.list.empty() && fr.reqs.empty() ? OFFLINE : READY; fr.at = SDL_GetTicks(); }
                unlock();
                LOG("ranking: amigos http %ld %zu amigos %zu pedidos %zu duelos", res.status, got.list.size(), got.reqs.size(), got.duels.size());
            }
            if (doPing) {
#ifndef __XSDK__
                if (!fakeBoard)
#endif
                {
                    yt::Request r; r.url = b + "v1/ping"; r.form = true; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 256; r.body = pBody;
                    auto res = net->send(r);
                    LOG("ranking: conteo http %ld", res.status);
                }
            }
            if (which >= 0) {
                yt::Request r; r.publicCa = true; r.timeoutMs = 15000; r.connectTimeoutMs = 8000; r.maxBytes = 16384;
                lock(); const string me = uid; unlock();
                r.url = b + "v1/top?b=" + (which == WEEK ? "week" : which == GLOBAL ? "all" : which == FRIENDS ? "friends" : "league") + "&uid=" + urlEncode(me) + (which == LEAGUE ? "&n=20" : "&n=10");
#ifndef __XSDK__
                decltype(net->send(r)) res;
                if (fakeBoard) {
                    const char* fakeLeague = std::getenv("XT_RANK_LEAGUE");
                    const char* fakeFriends = std::getenv("XT_RANK_FBOARD");
                    if (FILE* f = std::fopen(which == LEAGUE && fakeLeague ? fakeLeague : which == FRIENDS && fakeFriends ? fakeFriends : fakeBoard, "rb")) { char buf[4096]; size_t n; while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) res.body.append(buf, n); std::fclose(f); res.status = 200; }
                } else res = net->send(r);
#else
                auto res = net->send(r);
#endif
                Board got; bool ok = res.status == 200 && parseBoard(res.body, got);
                lock();
                if (ok && which == LEAGUE && got.league < 0) got.rows.clear();  // servidor antigo: respondeu o top global
                if (ok) { got.state = READY; got.at = SDL_GetTicks(); boards[which] = got; }
                else { boards[which].state = boards[which].rows.empty() ? OFFLINE : READY; boards[which].at = SDL_GetTicks(); }
                unlock();
                LOG("ranking: tabela %s http %ld linhas %zu", which == WEEK ? "semana" : which == GLOBAL ? "global" : which == FRIENDS ? "amigos" : "liga", res.status, got.rows.size());
            }
        }
    }
};
}  // namespace rank
