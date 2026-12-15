#pragma once
#include "search_worker.hpp"

struct SearchUI {
    yt::search::Filters filters, draft;
    bool filterOpen=false, listFocus=false;
    int filterRow=0, keyRow=0, keyCol=0, selected=0;
    search::Worker worker;
    struct Entry { std::string text, shown; bool recent=false; };
    std::vector<Entry> entries;
    std::vector<std::string> remote;
    std::string lastQuery, lastLanguage;
    bool lastActive=false;
    uint64_t fontRevision=0;
    float listWidth=0;
    i18n::Lang cachedLanguage=i18n::Lang::EN;
    std::string heading;
    // Animação do teclado: tecla apertada afunda; o destaque desliza entre as teclas.
    enum Action { NONE, KEY, SPACE, ERASE, SUBMIT, COMPLETE };
    // Lista de sugestões: barra com mola, entrada em cascata e pedidos ao main (apagar recente).
    float listY=-1, listV=0, listAcc=0;
    double entriesAt=-10;           // quando a lista mudou (segundos), para a cascata
    std::string erasedRecent;       // busca recente que o usuário apagou com X
    bool dirty=false;               // força reconstruir a lista
    bool keepList=false;            // depois de completar, o foco fica na lista enquanto chegam as sugestões
    int lastAction=NONE;            // ação deste quadro, para o som (main.cpp)
    int pressRow=-1, pressCol=-1; double pressAt=-10;
    float cursor[4]={-1,0,0,0};     // x, y, largura, altura do destaque animado
    std::string typed;  // texto do teclado físico (PC) deste quadro, para animar a tecla e tocar o som
    void press(int row,int col,int action) { pressRow=row; pressCol=col; pressAt=SDL_GetTicks()/1000.0; lastAction=action; }
    // Teclado como o de PC: números em cima com apagar, letras QWERTY escalonadas, Enter alto (linhas 1 e 2) e barra de espaço.
    // Colunas 0..9 são caracteres; a 10 é apagar (linha 0) ou Enter (linhas 1 e 2). Na barra, keyCol guarda a coluna de onde veio.
    bool pc=false;
    static const char* const* pcRows(i18n::Lang lang) {
        static const char* const en[]={"1234567890","qwertyuiop","asdfghjkl&","zxcvbnm-'."};
        static const char* const pt[]={"1234567890","qwertyuiop","asdfghjklç","zxcvbnm-'."};
        static const char* const es[]={"1234567890","qwertyuiop","asdfghjklñ","zxcvbnm-'."};
        static const char* const ar[]={"1234567890","ضصثقفغعهخح","شسيبلاتنمك","ءرةوزظطجدذ"};
        return lang==i18n::Lang::AR ? ar : lang==i18n::Lang::PT ? pt : lang==i18n::Lang::ES ? es : en;
    }
    void setPc(bool on) { if (pc!=on) { pc=on; resetFocus(); pressRow=-1; } }
    bool atLeft() const { return keyCol==0 || (pc && keyRow==4); }
    // x, y, largura e altura da tecla, a partir do canto do teclado (652 de largura nos dois estilos).
    static void keyBox(bool pc,int row,int col,float out[4]) {
        const float kw=58, kh=54, kg=8, aw=(652-16)/3.f, pitch=56;
        out[1]=row*(kh+kg); out[3]=kh;
        if (!pc) { out[0]=row<4 ? col*(kw+kg) : col*(aw+kg); out[2]=row<4 ? kw : aw; return; }
        static const float shift[]={0,28,42,70};
        if (row==4) { out[0]=70; out[2]=10*pitch-7; return; }
        out[0]=shift[row]+col*pitch; out[2]=pitch-7;
        if (col<10) return;
        if (row==0) out[2]=652-out[0];
        else { out[0]=602; out[2]=50; out[1]=kh+kg; out[3]=2*kh+kg; }
    }
    void resetFocus() { keyRow=keyCol=selected=0; listFocus=false; cursor[0]=-1; }
    static K value(const yt::search::Filters& f,int row) {
        const K types[]={K::AllResults,K::Videos,K::Channel,K::Playlists,K::Live};
        const K durations[]={K::SearchAny,K::SearchShort,K::SearchMedium,K::SearchLong};
        const K dates[]={K::SearchAny,K::SearchToday,K::SearchWeek,K::SearchMonth,K::SearchYear};
        const K orders[]={K::SearchRelevance,K::SearchViews};
        return row==0 ? types[f.type] : row==1 ? durations[f.duration] : row==2 ? dates[f.date] : orders[f.order];
    }
    static std::string summary(const yt::search::Filters& f,i18n::Lang lang) {
        std::string out;
        const int values[]={f.type,f.duration,f.date,f.order};
        for (int row=0;row<4;++row) if (values[row]) {
            if (!out.empty()) out+=" · ";
            const K shortDuration[]={K::SearchAny,K::SearchShortLabel,K::SearchMediumLabel,K::SearchLongLabel};
            out+=i18n::get(lang,row==1 ? shortDuration[f.duration] : value(f,row));
        }
        return out.empty() ? i18n::get(lang,K::SearchRelevance) : out;
    }
    void beginFilters(yt::search::Filters current) { draft=current; draft.normalize(); filterRow=0; filterOpen=true; }
    bool filterInput(Input& in) {
        if (in.hit(Input::B)) { filterOpen=false; return false; }
        if (in.hit(Input::UP)) filterRow=filterRow>=4 ? 3 : std::max(0,filterRow-1);
        if (in.hit(Input::DOWN)) filterRow=std::min(4,filterRow+1);
        bool left=in.hit(Input::LEFT), right=in.hit(Input::RIGHT), a=in.hit(Input::A);
        if (filterRow<4) {
            if (left) draft.change(filterRow,-1);
            if (right || a) draft.change(filterRow,1);
        } else {
            if (left || right) filterRow=filterRow==4 ? 5 : 4;
            if (a) { filters=filterRow==5 ? yt::search::Filters{} : draft; filterOpen=false; return true; }
        }
        if (in.hit(Input::X)) draft={};
        return false;
    }
    void update(gfx::Gfx& g,const std::string& query,const std::vector<std::string>& recent,i18n::Lang lang,bool active) {
        const char* language=i18n::code(lang);
        bool changed=dirty || active!=lastActive || query!=lastQuery || lastLanguage!=language;
        dirty=false;
        if (changed) {
            lastActive=active; lastQuery=query; lastLanguage=language; remote.clear();
            if (worker.thread) worker.select(active ? query : "",language);
        }
        changed=worker.poll(remote) || changed;
        float width=ui::narrow ? ui::W-200 : ui::W-910;
        changed=changed || fontRevision!=g.fontRevision || listWidth!=width || cachedLanguage!=lang;
        if (!changed) return;
        fontRevision=g.fontRevision; listWidth=width; cachedLanguage=lang;
        entries.clear();
        if (active) for (const auto& text:remote) entries.push_back({text,{},false});
        for (const auto& text:recent) {
            if (std::none_of(entries.begin(),entries.end(),[&](const Entry& e) { return e.text==text; })) entries.push_back({text,{},true});
        }
        for (auto& e:entries) e.shown=gfx::ellipsize(g,ui::F_BODY,e.text,width-(e.recent ? 126 : 36));
        heading=gfx::ellipsize(g,ui::F_H2,i18n::get(lang,remote.empty() ? K::RecentSearches : K::SearchSuggestions),width);
        selected=std::clamp(selected,0,std::max(0,int(entries.size())-1));
        if (entries.empty()) { if (!keepList) listFocus=false; }
        else if (keepList && !remote.empty()) { listFocus=true; selected=0; keepList=false; }
        entriesAt=SDL_GetTicks()/1000.0;
    }
    void typeKey(std::string& query,const char* const* keys) {
        const char* row=keys[keyRow]; int ci=0; size_t i=0;
        while (row[i]) { size_t start=i; gfx::utf8(row,i); if (ci++==keyCol) { if (query.size()<256) query.append(row+start,i-start); break; } }
        press(keyRow,keyCol,KEY);
    }
    std::string keyboardInput(Input& in,std::string& query,const char* const* keys) {
        auto backspace=[&]() { if (!query.empty()) { size_t i=query.size()-1; while (i && ((unsigned char)query[i]&0xc0)==0x80) --i; query.resize(i); } };
        std::string chosen;
        lastAction=NONE;
        // Teclado físico: a barra de espaço afunda "Espaço"; uma letra afunda a tecla igual na tela.
        if (!typed.empty()) {
            if (typed==" ") press(4,0,SPACE);
            else {
                int foundRow=-1, foundCol=-1;
                for (int rr=0;rr<4 && foundRow<0;++rr) {
                    const char* row=keys[rr]; size_t i=0; int c=0;
                    while (row[i]) { size_t start=i; gfx::utf8(row,i); if (typed==std::string(row+start,i-start)) { foundRow=rr; foundCol=c; break; } ++c; }
                }
                press(foundRow,foundCol,KEY);
            }
            typed.clear();
        }
        if (listFocus) {
            if (in.hit(Input::UP)) selected=std::max(0,selected-1);
            if (in.hit(Input::DOWN)) selected=std::min(std::max(0,int(entries.size())-1),selected+1);
            if (in.hit(Input::LEFT)) { listFocus=false; keepList=false; }
            // → completa: a sugestão vai para a barra sem buscar, para continuar digitando.
            if (in.hit(Input::RIGHT) && selected<int(entries.size()) && entries[selected].text.size()<255) {
                query=entries[selected].text+" "; selected=0; lastAction=COMPLETE; keepList=true;
            }
            // X numa busca recente: tira da lista (em sugestões normais X continua apagando a última letra).
            if (in.fired[Input::X] && selected<int(entries.size()) && entries[selected].recent) {
                in.hit(Input::X); erasedRecent=entries[selected].text; lastAction=ERASE;
            }
            if (in.hit(Input::A) && selected<int(entries.size())) { chosen=entries[selected].text; lastAction=SUBMIT; }
        } else {
            int cols=pc ? (keyRow<3 ? 11 : keyRow==3 ? 10 : 1) : keyRow<4 ? 10 : 3;
            if (pc) {
                // Enter ocupa duas linhas: descer dele vai à linha 3 e subir vai a apagar.
                if (in.hit(Input::UP) && keyRow>0) keyRow=keyCol==10 ? 0 : keyRow-1;
                if (in.hit(Input::DOWN) && keyRow<4) { if (keyCol==10 && keyRow>0) { keyRow=3; keyCol=9; } else ++keyRow; }
                if (in.hit(Input::LEFT) && keyCol>0 && keyRow<4) --keyCol;
                if (in.hit(Input::RIGHT)) {
                    if (keyRow<4 && keyCol+1<cols) ++keyCol;
                    else if (!entries.empty()) { listFocus=true; selected=0; }
                }
                if (in.hit(Input::A)) {
                    if (keyRow==4) { if (query.size()<256) query+=' '; press(4,0,SPACE); }
                    else if (keyCol==10 && keyRow==0) { backspace(); press(4,1,ERASE); }
                    else if (keyCol==10) { chosen=query; press(4,2,SUBMIT); }
                    else typeKey(query,keys);
                }
            }
            if (in.hit(Input::UP) && keyRow>0) { if (keyRow==4) keyCol=keyCol*3+1; --keyRow; }
            if (in.hit(Input::DOWN) && keyRow<4) { ++keyRow; if (keyRow==4) keyCol=std::min(2,keyCol/4); }
            if (in.hit(Input::LEFT) && keyCol>0) --keyCol;
            if (in.hit(Input::RIGHT)) {
                if (keyCol+1<cols) ++keyCol;
                else if (!entries.empty()) { listFocus=true; selected=0; }
            }
            if (in.hit(Input::A)) {
                if (keyRow<4) typeKey(query,keys);
                else if (keyCol==0) { if (query.size()<256) query+=' '; press(4,0,SPACE); }
                else if (keyCol==1) { backspace(); press(4,1,ERASE); }
                else { chosen=query; press(4,2,SUBMIT); }
            }
        }
        // Atalhos do controle também afundam a tecla correspondente na tela.
        if (in.hit(Input::X)) { backspace(); press(4,1,ERASE); }
        if (in.hit(Input::Y) && query.size()<256) { query+=' '; press(4,0,SPACE); }
        if (in.hit(Input::START)) { chosen=query; press(4,2,SUBMIT); }
        return chosen;
    }
    void draw(gfx::Gfx& g,const std::string& query,const char* const* keys,i18n::Lang lang,bool music,bool railFocus,double t) {
        auto tr=[&](K key) { return i18n::get(lang,key); };
        // (o véu de 55% sobre o fundo virou opacidade do brilho, em main.cpp: mesma cor, sem camada de tela cheia)
        gfx::textBox(g,ui::F_BIG,tr(K::Search),ui::X0,40,ui::W-200,ui::TEXT);
        if (!music) hint(g,ui::W-250,52,"LB",XG,tr(K::SearchFilters));
        float fx=ui::X0, fy=112, fw=ui::W-200;
        gfx::rect(g,fx,fy,fw,60,ui::SURFACE2,30);
        icon(g,1,fx+34,fy+30,ui::MUTED,ui::SURFACE2);
        float width=fw-90;
        if (query.empty()) gfx::textBox(g,ui::F_KEY,gfx::ellipsize(g,ui::F_KEY,tr(music ? K::MusicSearch : K::SearchPrompt),width),fx+62,fy+17,width,ui::FAINT);
        else gfx::textBox(g,ui::F_KEY,gfx::ellipsize(g,ui::F_KEY,query,width),fx+62,fy+17,width,ui::TEXT);
        if (std::fmod(t,1.0)<0.55) gfx::rect(g,g.rtlText ? fx+fw-18 : fx+fw-22,fy+16,3,28,ui::A1,1.5f);
        const float kx=ui::X0, ky=200, lift=4;
        const K acts[]={K::Space,K::Delete,K::Search};
        bool keyboardFocus=!listFocus && !railFocus;
        // Profundidade da tecla apertada: desce rápido e volta com leve atraso (180 ms).
        auto depth=[&](int rr,int c) {
            if (rr!=pressRow || c!=pressCol) return 0.f;
            float p=float((t-pressAt)/0.18);
            return p<0 || p>1 ? 0.f : float(std::sin(3.14159265*std::sqrt(p)));
        };
        auto keyRect=[&](int rr,int c,float out[4]) {
            keyBox(pc,rr,c,out); out[0]+=kx; out[1]+=ky;
        };
        // Destaque branco desliza com mola curta até a tecla focada.
        float target[4]; keyRect(keyRow,pc ? keyCol : std::min(keyCol,keyRow<4 ? 9 : 2),target);
        for (int k=0;k<4;++k) {
            if (cursor[0]<0) cursor[k]=target[k];
            else { cursor[k]+=(target[k]-cursor[k])*ui::ease(0.35f); if (std::abs(target[k]-cursor[k])<0.05f) cursor[k]=target[k]; }
        }
        auto cover=[&](const float r[4]) {  // quanto o destaque cobre esta tecla (0..1)
            if (!keyboardFocus) return 0.f;
            float ox=std::max(0.f,std::min(r[0]+r[2],cursor[0]+cursor[2])-std::max(r[0],cursor[0]));
            float oy=std::max(0.f,std::min(r[1]+r[3],cursor[1]+cursor[3])-std::max(r[1],cursor[1]));
            return std::min(1.f,ox*oy/(r[2]*r[3]));
        };
        auto drawKey=[&](int rr,int c,const std::string& label,int font,Color face) {
            float r[4]; keyRect(rr,c,r);
            const bool erase=pc && rr==0 && c==10, enter=pc && rr>0 && rr<4 && c==10;
            float d=erase ? depth(4,1) : enter ? depth(4,2) : depth(rr,c), cv=cover(r);
            // Base escura dá relevo; a face desce sobre ela ao apertar e encolhe um pouco.
            gfx::rect(g,r[0],r[1]+lift,r[2],r[3],ui::mix(face,ui::BG,0.55f),14);
            float sink=d*lift, inset=d*1.5f;
            Color top=ui::mix(face,ui::TEXT,cv);
            gfx::rect(g,r[0]+inset,r[1]+sink+inset,r[2]-2*inset,r[3]-2*inset,top,14);
            if (d>0) gfx::rect(g,r[0]+inset,r[1]+sink+inset,r[2]-2*inset,r[3]-2*inset,ui::alpha(ui::A1,0.25f*d),14);
            Color ink=ui::mix(ui::TEXT,ui::INK,cv);
            if (erase || enter) {  // seta de apagar e seta de Enter, como nas teclas de verdade
                const float cx=r[0]+r[2]/2, cy=r[1]+r[3]/2+sink;
                gfx::triangle(g,cx-15,cy,cx-5,cy-8,cx-5,cy+8,ink);
                gfx::rect(g,cx-7,cy-1.5f,enter ? 19 : 22,3,ink,1);
                if (enter) gfx::rect(g,cx+10,cy-14,3,15.5f,ink,1);
                return;
            }
            gfx::text(g,font,label,r[0]+r[2]/2,r[1]+sink+(rr<4 ? 15 : 16),ink,1);
        };
        for (int rr=0;rr<4;++rr) {
            const char* row=keys[rr]; size_t i=0; int c=0;
            while (row[i]) {
                size_t start=i; gfx::utf8(row,i);
                drawKey(rr,c,std::string(row+start,i-start),ui::F_KEY,ui::SURFACE2); ++c;
            }
        }
        if (pc) { drawKey(0,10,"",ui::F_KEY,ui::SURFACE2); drawKey(1,10,"",ui::F_KEY,ui::A1); drawKey(4,0,tr(K::Space),ui::F_BODY,ui::SURFACE2); }
        else for (int c=0;c<3;++c) drawKey(4,c,tr(acts[c]),ui::F_BODY,c==2 ? ui::A1 : ui::SURFACE2);
        float rx=ui::narrow ? ui::X0 : 846, top=ui::narrow ? 536 : 198;
        gfx::textBox(g,ui::F_H2,heading,rx,top,listWidth,ui::TEXT);
        int visible=ui::narrow ? 1 : 8;
        int first=listFocus ? std::max(0,selected-visible+1) : 0;
        float rowHeight=ui::large ? 49 : 45;
        int last=std::min(first+visible,int(entries.size()));
        bool listFocused=listFocus && !railFocus;
        // Entrada em cascata: cada linha desliza da direita com 45 ms de atraso em relação à anterior.
        auto appear=[&](int i) { float p=float((t-entriesAt-(i-first)*0.045)/0.25); p=std::clamp(p,0.f,1.f); return 1-(1-p)*(1-p); };
        for (int i=first;i<last;++i) {
            float a=appear(i), y=top+40+(i-first)*rowHeight;
            gfx::rect(g,rx+(1-a)*30,y,listWidth,rowHeight-5,ui::alpha(ui::SURFACE2,a),16);
        }
        // Barra de seleção com mola (borda RGB ou branca, conforme Configurações).
        float pillY=0;
        if (listFocused && selected>=first && selected<last) {
            float target=top+40+(selected-first)*rowHeight;
            if (listY<0) { listY=target; listV=0; }
            for (listAcc+=ui::dt60; listAcc>=1; listAcc-=1) { listV=(listV+(target-listY)*0.24f)*0.6f; listY+=listV; }
            if (std::abs(target-listY)<0.05f && std::abs(listV)<0.05f) { listY=target; listV=0; }
            float stretch=std::min(std::abs(listV)*1.4f,18.f);
            pillY=listY-stretch/2;
            rgbRing(g,rx,pillY,listWidth,rowHeight-5+stretch,16,1,9999);
            gfx::rect(g,rx,pillY,listWidth,rowHeight-5+stretch,ui::TEXT,16);
        } else listY=-1;
        std::string lowerQuery=query;
        for (auto& c:lowerQuery) c=char(std::tolower(static_cast<unsigned char>(c)));
        while (!lowerQuery.empty() && lowerQuery.back()==' ') lowerQuery.pop_back();
        for (int i=first;i<last;++i) {
            const auto& entry=entries[i];
            float a=appear(i), y=top+40+(i-first)*rowHeight, x=rx+16+(1-a)*30;
            float cover=listFocused ? std::clamp(1-std::abs(listY-y)/(rowHeight-5),0.f,1.f) : 0.f;
            Color strong=ui::alpha(ui::mix(ui::TEXT,ui::INK,cover),a), soft=ui::alpha(ui::mix(ui::MUTED,rgb(0x52525b),cover),a);
            float maxW=listWidth-(entry.recent ? 126 : 36);
            // Resalta o que a sugestão acrescenta: o já digitado fica suave, o resto em seminegrito.
            std::string lower=entry.shown;
            for (auto& c:lower) c=char(std::tolower(static_cast<unsigned char>(c)));
            size_t at=lowerQuery.empty() || g.rtlText ? std::string::npos : lower.find(lowerQuery);
            if (at==std::string::npos) gfx::textBox(g,ui::F_BODY,entry.shown,x,y+9,maxW,strong);
            else {
                std::string pre=entry.shown.substr(0,at), mid=entry.shown.substr(at,lowerQuery.size()), post=entry.shown.substr(at+lowerQuery.size());
                if (!pre.empty()) x+=gfx::text(g,ui::F_CHAN,pre,x,y+10,strong);
                x+=gfx::text(g,ui::F_BODY,mid,x,y+9,soft);
                if (!post.empty()) gfx::text(g,ui::F_CHAN,post,x,y+10,strong);
            }
            if (entry.recent) gfx::textBox(g,ui::F_TINY,tr(K::SearchRecentTag),rx+listWidth-104,y+12,listFocused && i==selected ? 64 : 92,cover>0.5f ? ui::alpha(ui::INK,a) : ui::alpha(ui::MUTED,a));
        }
        if (entries.empty()) gfx::textBox(g,ui::F_SMALL,gfx::ellipsize(g,ui::F_SMALL,tr(K::RecentEmpty),listWidth),rx,top+40,listWidth,ui::FAINT);
        float hx=hint(g,ui::X0,ui::H-40,"A",XA,tr(listFocus ? K::Search : K::Type));
        if (listFocus) hx=hint(g,hx,ui::H-40,i18n::get(lang,K::BtnRight),XG,tr(K::SearchComplete));
        bool recentFocus=listFocus && selected<int(entries.size()) && entries[selected].recent;
        hx=hint(g,hx,ui::H-40,"X",XX,tr(recentFocus ? K::SearchRemoveRecent : K::Delete));
        hx=hint(g,hx,ui::H-40,"Menu",XG,tr(K::Search));
        hx=hint(g,hx,ui::H-40,"B",XB,tr(K::Back));
        if (lang==i18n::Lang::AR) hint(g,ui::X0,ui::H-82,"RB",XG,tr(K::KeyboardToggle));
    }
    void drawFilters(gfx::Gfx& g,i18n::Lang lang) {
        auto tr=[&](K key) { return i18n::get(lang,key); };
        gfx::rect(g,0,0,ui::W,720,{0,0,0,0.88f});
        float w=std::min(860.f,ui::W-160), x=(ui::W-w)/2;
        gfx::rect(g,x,54,w,612,ui::SURFACE,28);
        gfx::textBox(g,ui::F_BIG,tr(K::SearchFilters),x+32,80,w-64,ui::TEXT);
        const K labels[]={K::SearchType,K::SearchDuration,K::SearchDate,K::SearchOrder};
        for (int row=0;row<4;++row) {
            float y=146+row*86; bool focus=filterRow==row, disabled=draft.disabled(row);
            gfx::rect(g,x+26,y,w-52,78,focus ? ui::TEXT : ui::SURFACE2,15);
            gfx::Color color=focus ? ui::INK : disabled ? ui::FAINT : ui::TEXT;
            gfx::textBox(g,ui::F_CHAN,tr(labels[row]),x+46,y+8,w-92,color);
            gfx::textBox(g,ui::F_KEY,tr(value(draft,row)),x+46,y+38,w-92,color);
        }
        float bw=(w-66)/2;
        for (int i=0;i<2;++i) {
            bool focus=filterRow==4+i; float bx=x+26+i*(bw+14);
            gfx::rect(g,bx,504,bw,62,focus ? ui::TEXT : ui::SURFACE2,20);
            gfx::textBox(g,ui::F_KEY,tr(i ? K::SearchClear : K::SearchApply),bx+20,523,bw-40,focus ? ui::INK : ui::TEXT);
        }
        float hx=hint(g,x+32,610,tr(K::BtnVertical),XG,tr(K::ChooseRow));
        hx=hint(g,hx,610,tr(K::BtnHorizontal),XG,tr(K::ChangeValue));
        if (filterRow>=4) hx=hint(g,hx,610,"A",XA,tr(filterRow==5 ? K::SearchClear : K::SearchApply));
        hint(g,hx,610,"B",XB,tr(K::Back));
    }
};
