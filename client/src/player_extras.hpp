#pragma once
#include <SDL3/SDL.h>
#include "yt/player_extras.hpp"
#include "yt/thread.hpp"

// Um pedido de página em voo; a revisão impede publicar dados do vídeo anterior.
struct PlayerExtras {
  enum Kind { VOTES, COMMENTS, MORE, REPLIES };
  struct Reply { uint64_t revision=0; Kind kind=VOTES; yt::extras::Comments page; yt::extras::Votes votes; std::string thread; };
  SDL_Mutex* mu=SDL_CreateMutex(); SDL_Condition* cv=SDL_CreateCondition();
  SDL_Thread* thread=nullptr;
  std::atomic_bool stop{false};
  uint64_t revision=0;
  std::string id, language="en", continuation, replyToken, replyThread;
  bool wantVotes=false, wantComments=false, wantReplies=false, wantNewest=false, ready=false;
  Reply reply;
  bool loading=false, loaded=false, appending=false, newest=false;
  yt::extras::Comments page;
  // Respostas abertas: um comentário por vez (o selecionado).
  std::string repliesFor; yt::extras::Comments replies; bool repliesLoading=false;
  uint64_t pageAt=0;  // quando a página atual chegou (cascata de entrada)
  yt::extras::Votes votes;
  std::string likesLabel, dislikesLabel;
  int selected=0, line=0;
  void init() { thread=yt::worker([](void* p) { static_cast<PlayerExtras*>(p)->run(); return 0; },"comments",this); }
  void select(const std::string& video, const std::string& lang) {
    SDL_LockMutex(mu);
    ++revision; id=video; language=lang; wantVotes=!id.empty(); wantComments=ready=false; continuation.clear();
    SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
    page={}; votes={}; likesLabel.clear(); dislikesLabel.clear(); selected=line=0; loaded=loading=appending=newest=false;
    repliesFor.clear(); replies={}; repliesLoading=false;
  }
  void request(bool more=false) {
    if (loading || (more && page.continuation.empty())) return;
    if (!thread) { page.error="comments_worker"; loaded=true; return; }
    // "Mais" com itens já na tela acrescenta no fim; sem itens (erro) recomeça.
    appending=more && !page.items.empty();
    SDL_LockMutex(mu); continuation=more ? page.continuation : ""; wantComments=true; wantNewest=newest;
    SDL_SignalCondition(cv); SDL_UnlockMutex(mu); loading=true;
  }
  // Troca a ordem (Mais relevantes / Mais recientes) e recarrega do começo.
  void sort(bool recent) {
    if (newest==recent || !thread) return;
    newest=recent; page.items.clear(); page.continuation.clear(); page.error.clear(); selected=line=0;
    repliesFor.clear(); replies={}; repliesLoading=false;
    loading=false; request();
  }
  void requestReplies(const yt::extras::Comment& c) {
    if (!thread || c.replyToken.empty()) return;
    repliesFor=c.id; replies={}; repliesLoading=true;
    SDL_LockMutex(mu); replyToken=c.replyToken; replyThread=c.id; wantReplies=true;
    SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
  }
  bool poll() {
    SDL_LockMutex(mu);
    bool changed=ready && reply.revision==revision;
    if (changed) {
      if (reply.kind==REPLIES) {
        if (reply.thread==repliesFor) { replies=std::move(reply.page); repliesLoading=false; }
      } else if (reply.kind==COMMENTS || reply.kind==MORE) {
        bool append=reply.kind==MORE && appending;
        // Falha mantém a página e o token: A tenta de novo do mesmo ponto.
        if (!reply.page.error.empty()) page.error=std::move(reply.page.error);
        else if (append) {
          page.error.clear();
          // Páginas seguintes entram no fim sem mexer na seleção.
          for (auto& c : reply.page.items) if (page.items.size()<100) page.items.push_back(std::move(c));  // memória do console
          page.continuation=std::move(reply.page.continuation);
        } else { page=std::move(reply.page); selected=line=0; pageAt=SDL_GetTicks(); }
        loading=appending=false; loaded=true;
      } else {
        votes=reply.votes;
        likesLabel=votes.available ? std::to_string(votes.likes) : "";
        dislikesLabel=votes.available ? std::to_string(votes.dislikes)+" · RYD" : "";
      }
    }
    ready=false; SDL_SignalCondition(cv); SDL_UnlockMutex(mu); return changed;
  }
  void run() {
    auto net=yt::https(&stop); yt::extras::Client client(*net);
    while (!stop) {
      SDL_LockMutex(mu);
      while (!stop && (ready || (!wantVotes && !wantComments && !wantReplies))) SDL_WaitConditionTimeout(cv,mu,100);
      if (stop) { SDL_UnlockMutex(mu); break; }
      auto video=id, lang=language, token=continuation; auto rev=revision; bool recent=wantNewest;
      Reply result; result.revision=rev;
      if (wantComments) { result.kind=token.empty() ? COMMENTS : MORE; wantComments=false; }
      else if (wantReplies) { result.kind=REPLIES; token=replyToken; result.thread=replyThread; wantReplies=false; }
      else { result.kind=VOTES; wantVotes=false; }
      SDL_UnlockMutex(mu);
      if (result.kind==COMMENTS || result.kind==MORE) result.page=client.comments(video,token,lang,recent);
      else if (result.kind==REPLIES) result.page=client.replies(token,lang);
      else result.votes=client.votes(video,SDL_GetTicks());
      SDL_LockMutex(mu);
      if (revision==rev) { reply=std::move(result); ready=true; }
      SDL_UnlockMutex(mu);
    }
  }
  void close() {
    if (!mu) return;
    stop=true; SDL_LockMutex(mu); SDL_BroadcastCondition(cv); SDL_UnlockMutex(mu);
    if (thread) SDL_WaitThread(thread,nullptr);
    SDL_DestroyCondition(cv); SDL_DestroyMutex(mu);
    thread=nullptr; mu=nullptr; cv=nullptr;
  }
  ~PlayerExtras() { close(); }
};
