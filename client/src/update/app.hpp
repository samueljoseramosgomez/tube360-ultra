#pragma once
#include "common.hpp"
#ifndef TUBE360_BUILD_ID
#define TUBE360_BUILD_ID 1
#endif
#ifndef TUBE360_VERSION
#define TUBE360_VERSION "0.3.0-dev"
#endif
#include <vector>
namespace updates {
inline constexpr int buildId=TUBE360_BUILD_ID;
inline constexpr const char* appVersion=TUBE360_VERSION;
// Novidades de uma versão publicada (updates/history.json, assinado à parte com a chave do app).
struct Change {
    int build=0;
    string version,notesEn,notesPt,notesEs;
};
struct Manifest {
    int build=0, size=0;
    string version,url,hash,notesEn,notesPt,notesEs;  // es: opcional (Tube360 Ultra)
    // Versões entre a instalada (exclusive) e esta (inclusive), da mais nova à mais antiga; vazio = só as notas acima.
    std::vector<Change> history;
};
bool decodeManifest(const string&,Manifest&);
bool decodeHistory(const string&,std::vector<Change>&);
class AppUpdate {
    string dir,key,bytes,sig,phase;
    Trace trace;
    int highest=buildId;
    bool valid=true;
    bool save();
    bool checkPending(const Manifest&);
    bool restore(string&);
public:
    AppUpdate(string directory,string publicKey,Trace observer = {});
    string pending() const {return dir+"tube360.next.xex";}
    string executable() const {return dir+"tube360.xex";}
    int highWater() const {return highest;}
    bool stagedManifest(Manifest& m) const {return valid && phase=="staged" && decodeManifest(bytes,m);}
    bool stage(const string& manifest,const string& signature,string& error);
    // Só o launcher chama prepare. Uma tentativa sem confirmação volta ao backup no próximo início.
    string prepare(string& error);
    bool failed(string& error);
    bool confirm(int runningBuild);
};
}
