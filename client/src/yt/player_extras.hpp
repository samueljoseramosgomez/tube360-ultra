#pragma once
#include "catalog.hpp"
#include "locale.hpp"
#include <map>

namespace yt::extras {
using namespace catalog;
struct Comment {
  string id, author, text, likes, time;
  string replies, replyToken;            // total de respostas ("985") e a continuação que as carrega
  bool pinned = false, hearted = false, creator = false;
};
struct Comments { std::vector<Comment> items; string continuation, error; };
struct Votes { int64_t likes = 0, dislikes = 0; bool available = false; };

inline string bounded(string s, size_t limit) {
  s = clean(std::move(s));
  if (s.size() > limit) {
    size_t end = limit;
    while (end && (static_cast<unsigned char>(s[end]) & 0xc0) == 0x80) --end;
    s.resize(end);
  }
  return s;
}
inline string token(const J& v) {
  if (const auto* cmd = find(v,"continuationCommand")) return str(*cmd,"token");
  if (const auto* next = find(v,"nextContinuationData")) return str(*next,"continuation");
  return {};
}
// Um comentário a partir do nó que o contém (commentRenderer antigo ou commentViewModel com as entidades em root).
inline bool readComment(const J& node, const J& root, Comment& c) {
  if (const auto* old = find(node,"commentRenderer")) {
    c.id=str(*old,"commentId"); c.author=text(get(*old,"authorText")); c.text=text(get(*old,"contentText"));
    c.likes=text(get(*old,"voteCount")); c.time=text(get(*old,"publishedTimeText"));
    c.pinned=old->contains("pinnedCommentBadge"); c.creator=flag(*old,"authorIsChannelOwner");
    if (const auto* heart=find(*old,"creatorHeartRenderer")) c.hearted=flag(*heart,"isHearted");
    const auto& count=get(*old,"replyCount");
    if (count.is<double>() && count.get<double>()>0) c.replies=std::to_string((long long)count.get<double>());
    return !c.id.empty();
  }
  const J* view=find(node,"commentViewModel");
  if (!view) return false;
  if (!view->contains("commentKey")) view=find(*view,"commentViewModel");
  if (!view) return false;
  c.pinned=!str(*view,"pinnedText").empty();
  const auto& mutations = array(get(get(get(root,"frameworkUpdates"),"entityBatchUpdate"),"mutations"));
  string stateKey;
  for (const auto& m : mutations) if (str(m,"entityKey") == str(*view,"commentKey")) {
    const auto& entity = get(get(m,"payload"),"commentEntityPayload");
    const auto& props = get(entity,"properties");
    c.id=str(props,"commentId"); c.author=str(get(entity,"author"),"displayName"); c.text=text(get(props,"content"));
    c.likes=str(get(entity,"toolbar"),"likeCountNotliked"); c.time=str(props,"publishedTime");
    c.replies=str(get(entity,"toolbar"),"replyCount"); c.creator=flag(get(entity,"author"),"isCreator");
    stateKey=str(props,"toolbarStateKey");
    break;
  }
  if (stateKey.empty()) stateKey=str(*view,"toolbarStateKey");
  if (!stateKey.empty()) for (const auto& m : mutations) if (str(m,"entityKey") == stateKey) {
    c.hearted=str(get(get(m,"payload"),"engagementToolbarStateEntityPayload"),"heartState")=="TOOLBAR_HEART_STATE_HEARTED";
    break;
  }
  if (c.id.empty()) c.id = str(*view,"commentId");
  return !c.id.empty();
}
inline void tidy(Comment& c) {
  c.author=bounded(c.author,240); c.text=bounded(c.text,4000);  // 4 KB bastam para a tela (60 linhas)
  c.likes=bounded(c.likes.empty() ? "0" : c.likes,80); c.time=bounded(c.time,160);
  c.replies=bounded(c.replies,40); if (c.replies=="0") c.replies.clear();
  if (c.replyToken.size()>16384) c.replyToken.clear();
}
inline void threads(const J& v, const J& root, Comments& out, std::set<string>& seen) {
  if (out.items.size() >= 60) return;
  if (v.is<Object>()) {
    if (v.contains("commentThreadRenderer")) {
      const auto& thread = get(v,"commentThreadRenderer");
      Comment c;
      if (!readComment(thread,root,c)) return;
      c.replyToken=token(get(thread,"replies"));
      if (seen.insert(c.id).second) {
        tidy(c); if (c.replies.empty()) c.replyToken.clear();
        out.items.push_back(std::move(c));
      }
      return; // A continuação das respostas não pode virar a próxima página de comentários.
    }
    if (v.contains("continuationItemRenderer")) {
      auto t = token(get(v,"continuationItemRenderer"));
      if (t.size() <= 16384) out.continuation = std::move(t);
      return;
    }
    for (const auto& kv : v.get<Object>()) threads(kv.second,root,out,seen);
  } else for (const auto& x : array(v)) threads(x,root,out,seen);
}
inline Comments parseComments(const J& root) {
  Comments out; std::set<string> seen;
  if (const auto* section = findValue(root,"sectionIdentifier","comment-item-section")) threads(*section,root,out,seen);
  // Cabeçalho e corpo podem ter o mesmo targetId em comandos separados.
  for (const char* k : {"onResponseReceivedEndpoints","onResponseReceivedActions"}) {
    for (const auto& action : array(get(root,k))) {
      for (const char* cmd : {"reloadContinuationItemsCommand","appendContinuationItemsAction"}) {
        const auto& value = get(action,cmd);
        if (str(value,"targetId").find("comments-section") == 0) threads(value,root,out,seen);
      }
    }
  }
  return out;
}

// Respostas de um comentário: itens commentViewModel/commentRenderer soltos em appendContinuationItemsAction.
inline Comments parseReplies(const J& root) {
  Comments out; std::set<string> seen;
  for (const char* k : {"onResponseReceivedEndpoints","onResponseReceivedActions"}) {
    for (const auto& action : array(get(root,k))) {
      const auto& value = get(action,"appendContinuationItemsAction");
      if (str(value,"targetId").find("comment-replies-item") != 0) continue;
      for (const auto& item : array(get(value,"continuationItems"))) {
        if (out.items.size() >= 30) break;
        if (!item.is<Object>() || item.contains("continuationItemRenderer")) continue;
        Comment c;
        if (readComment(item,root,c) && seen.insert(c.id).second) { tidy(c); c.replies.clear(); c.replyToken.clear(); out.items.push_back(std::move(c)); }
      }
    }
  }
  return out;
}

// GetCommentsSectionParams do InnerTube (mesmo esquema publicado pelo YouTube.js).
inline string firstToken(const string& id, bool newest = false) {
  auto field=[](unsigned key,const string& bytes) { return string(1,char((key<<3)|2))+char(bytes.size())+bytes; };
  string opts=field(4,id)+(newest ? string("\x30\x01",2) : string())+string("\x78\x02",2);  // campo 6 = ordem (1 = mais recentes)
  string payload=field(2,field(2,id))+string("\x18\x06",2)+field(6,field(4,opts)+field(8,"comments-section"));
  static const char* alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  string out; unsigned bits=0; int n=0;
  for (unsigned char c : payload) { bits=(bits<<8)|c; n+=8; while (n>=6) { n-=6; out+=alphabet[(bits>>n)&63]; } }
  if (n) out+=alphabet[(bits<<(6-n))&63];
  while (out.size()%4) out+='=';
  string escaped;
  for (char c : out) { if (c=='+') escaped+="%2B"; else if (c=='/') escaped+="%2F"; else if (c=='=') escaped+="%3D"; else escaped+=c; }
  return escaped;
}

class Client {
  Transport& net;
  J context;
  string language;
  std::shared_ptr<const updates::Rules> policy;
  struct Cache { Votes votes; uint64_t expires; };
  std::map<string,Cache> cache;
  Response next(const string& fields, const string& lang) {
    auto current=updates::rules();
    if (!policy || current->version!=policy->version) {context=J();policy=std::move(current);}
    if (!context.is<Object>() || language != lang) {
      Request page; page.url=policy->s("webOrigin")+"/?hl="+lang;
      page.agent=policy->s("catalogAgent");
      auto r = net.send(page);
      if (failureOf(r) != Failure::NONE) return r;
      auto key = r.body.find(policy->s("contextMarker"));
      auto begin = key == string::npos ? string::npos : r.body.find('{',key+policy->s("contextMarker").size());
      auto end = jsonEnd(r.body,begin);
      if (end == string::npos || end-begin > 65536 || !parse(r.body.substr(begin,end-begin),context) ||
          str(get(context,"client"),"clientName") != policy->s("webName")) return {0,{},"comments_context"};
      context.get<Object>()["client"].get<Object>()["hl"] = J(lang);
      context.get<Object>()["client"].get<Object>()["gl"] = J(string(localeRegion(lang)));
      language=lang;
    }
    Request r; r.url=policy->api("next");r.agent=policy->s("catalogAgent");
    r.body="{\"context\":"+context.serialize()+","+fields+"}";
    r.headers={policy->s("clientNameHeader")+": "+policy->s("webCode"),policy->s("clientVersionHeader")+": "+str(get(context,"client"),"clientVersion")};
    return net.send(r);
  }
public:
  explicit Client(Transport& t) : net(t) {}
  Comments comments(const string& id, const string& continuation, const string& lang, bool newest = false) {
    if (!videoId(id) || continuation.size()>16384) return {{},{},"comments_input"};
    string cursor=continuation.empty() ? firstToken(id,newest) : continuation;
    Comments out; std::set<string> visited;
    for (int page=0;page<3;++page) {
      visited.insert(cursor);
      auto r=next("\"continuation\":"+J(cursor).serialize(),lang); J root;
      if (failureOf(r)!=Failure::NONE || !parse(r.body,root) || root.contains("error")) return {{},{},"comments_request"};
      out=parseComments(root);
      if (visited.count(out.continuation)) out.continuation.clear();
      if (!out.items.empty() || out.continuation.empty()) break;
      cursor=out.continuation;
    }
    return out;
  }
  Comments replies(const string& token, const string& lang) {
    if (token.empty() || token.size()>16384) return {{},{},"replies_input"};
    auto r=next("\"continuation\":"+J(token).serialize(),lang); J root;
    if (failureOf(r)!=Failure::NONE || !parse(r.body,root) || root.contains("error")) return {{},{},"replies_request"};
    return parseReplies(root);
  }
  Votes votes(const string& id, uint64_t now) {
    if (!videoId(id)) return {};
    auto it=cache.find(id);
    if (it!=cache.end() && now<it->second.expires) return it->second.votes;
    Request request; request.url="https://returnyoutubedislikeapi.com/votes?videoId="+id;
    // O endpoint público recusa o agente genérico do app com HTTP 403.
    request.agent=updates::rules()->s("catalogAgent");
    auto r=net.send(request);
    J root; Votes out;
    if (failureOf(r)==Failure::NONE && parse(r.body,root) && str(root,"id")==id && !flag(root,"deleted")) {
      auto number=[&](const char* k) { const auto& n=get(root,k); return n.is<double>() && std::isfinite(n.get<double>()) &&
          n.get<double>()>=0 && n.get<double>()<=1e12 && std::floor(n.get<double>())==n.get<double>(); };
      if (number("likes") && number("dislikes")) out={int64_t(get(root,"likes").get<double>()),int64_t(get(root,"dislikes").get<double>()),true};
    }
    if (cache.size()>=32) cache.erase(cache.begin());
    cache[id]={out,now+(out.available ? 300000 : 30000)};
    return out;
  }
};
}
