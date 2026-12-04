#pragma once
// Incluído depois das peças Series do main, como os demais painéis nativos.
namespace sponsorblock {
inline K modeLabel(int mode) { return mode==OFF ? K::SponsorOff : mode==AUTO ? K::SponsorAuto : K::SponsorButton; }
inline K categoryLabel(unsigned category) {
    static const K labels[yt::sponsorblock::CATEGORY_COUNT]={K::SponsorCatSponsor,K::SponsorCatSelfpromo,K::SponsorCatInteraction,
        K::SponsorCatIntro,K::SponsorCatOutro,K::SponsorCatPreview,K::SponsorCatHook,K::SponsorCatFiller,K::SponsorCatMusic};
    return category<yt::sponsorblock::CATEGORY_COUNT ? labels[category] : K::None;
}
struct UI {
    static constexpr int columns=2, categoryRows=(int(yt::sponsorblock::CATEGORY_COUNT)+columns-1)/columns;
    bool open=false;
    // 0 = modo; 1..CATEGORY_COUNT = categorias em grade de duas colunas, por linha.
    int row=0;
    i18n::Lang language=i18n::Lang::Count;
    float width=0, fontSize=0, skipWidth=0, undoWidth=0, skippedWidth=0;
    std::array<std::string,COUNT> modes;
    std::array<std::string,yt::sponsorblock::CATEGORY_COUNT> categoryNames;
    std::array<int,yt::sponsorblock::CATEGORY_COUNT> categoryFonts{};
    std::string skipLabel, skippedLabel, undoLabel, credit, modeTitle, categoriesTitle;
    std::vector<std::string> warning;
    static constexpr float gap=12, labelPad=18+44+30;
    static float cellWidth() { return (ui::W-ui::X0-64-gap*(columns-1))/columns; }
    // Moldura de foco animada (x, y, largura, altura); negativo = posicionar sem animar.
    float ring[4]={-1,0,0,0};
    void show() { open=true; row=0; ring[0]=-1; }
    void moveRing(float x, float y, float w, float h) {
        const float target[4]={x,y,w,h};
        for (int i=0;i<4;++i) {
            if (ring[0]<0) ring[i]=target[i];
            else { ring[i]+=(target[i]-ring[i])*ui::ease(.3f); if (std::abs(target[i]-ring[i])<.05f) ring[i]=target[i]; }
        }
    }
    void prepare(gfx::Gfx& g, i18n::Lang lang) {
        if (language==lang && width==ui::W && fontSize==g.fonts[ui::F_SMALL].size) return;
        language=lang; width=ui::W; fontSize=g.fonts[ui::F_SMALL].size;
        for (int i=0;i<COUNT;++i) modes[i]=i18n::get(lang,modeLabel(i));
        // Rótulo que não cabe ao lado do interruptor desce para a fonte menor e, por fim, é encurtado.
        float labelW=cellWidth()-labelPad;
        for (unsigned c=0;c<yt::sponsorblock::CATEGORY_COUNT;++c) {
            std::string name=i18n::get(lang,categoryLabel(c));
            int font=gfx::textWidth(g,ui::F_SMALL,name)>labelW && gfx::textWidth(g,ui::F_TINY,name)<=labelW ? ui::F_TINY : ui::F_SMALL;
            categoryFonts[c]=font; categoryNames[c]=gfx::ellipsize(g,font,name,labelW);
        }
        skipLabel=i18n::get(lang,K::SponsorSkip); undoLabel=i18n::get(lang,K::SponsorUndo);
        skippedLabel=i18n::get(lang,K::SponsorSkipped); credit=i18n::get(lang,K::SponsorCredit);
        modeTitle=i18n::get(lang,K::SponsorMode); categoriesTitle=i18n::get(lang,K::SponsorCategories);
        skipWidth=gfx::textWidth(g,ui::F_SMALL,skipLabel); undoWidth=gfx::textWidth(g,ui::F_SMALL,undoLabel);
        skippedWidth=gfx::textWidth(g,ui::F_SMALL,skippedLabel);
        warning=gfx::wrap(g,ui::F_SMALL,i18n::get(lang,K::SponsorWarning),ui::W-ui::X0-96,2);
    }
    // Devolve true quando o modo ou as categorias mudaram (para salvar).
    bool input(Input& in, int& mode, unsigned& categories) {
        const int count=int(yt::sponsorblock::CATEGORY_COUNT);
        if (in.hit(Input::B)) { open=false; return false; }
        if (row==0) {
            int direction=in.hit(Input::LEFT) ? -1 : (in.hit(Input::RIGHT) || in.hit(Input::A)) ? 1 : 0;
            if (in.hit(Input::DOWN)) row=1;
            if (direction) { mode=(mode+direction+COUNT)%COUNT; return true; }
            return false;
        }
        int index=row-1, r=index/columns, c=index%columns;
        if (in.hit(Input::UP)) row=r==0 ? 0 : row-columns;
        else if (in.hit(Input::DOWN) && index+columns<count) row+=columns;
        else if (in.hit(Input::LEFT) && c>0) --row;
        else if (in.hit(Input::RIGHT) && c+1<columns && index+1<count) ++row;
        else if (in.hit(Input::A)) { categories^=yt::sponsorblock::categoryBit(unsigned(index)); return true; }
        return false;
    }
    static void toggle(gfx::Gfx& g, float x, float y, bool on, bool focused) {
        const float w=44, h=24;
        gfx::rect(g,x,y,w,h,on ? ui::A1 : focused ? ui::alpha(ui::TEXT,.25f) : ui::alpha(ui::TEXT,.14f),h/2);
        float knob=h-6;
        gfx::rect(g,on ? x+w-knob-3 : x+3,y+3,knob,knob,on ? ui::TEXT : ui::MUTED,knob/2);
    }
    void drawSettings(gfx::Gfx& g, int mode, unsigned categories, i18n::Lang lang) {
        prepare(g,lang);
        float x=ui::X0, w=ui::W-x-64;
        gfx::textBox(g,ui::F_BIG,i18n::get(lang,K::SponsorBlock),x,32,w,ui::TEXT);
        gfx::textBox(g,ui::F_SMALL,i18n::get(lang,K::SavedAutomatically),x,90,w,ui::MUTED);
        // Modo: uma linha com < valor >.
        float y=128, rowH=ui::large ? 60 : 52;
        bool modeFocus=row==0;
        const float cellH=ui::large ? 48 : 42, rowGap=ui::large ? 6 : 8, cellW=cellWidth();
        float gridY=y+rowH+16+g.fonts[ui::F_SMALL].lineH+8;
        if (modeFocus) moveRing(x,y,w,rowH);
        else {
            int index=row-1;
            moveRing(x+(index%columns)*(cellW+gap),gridY+(index/columns)*(cellH+rowGap),cellW,cellH);
        }
        // A moldura desliza entre o modo e as categorias; as células desenhadas depois cobrem o centro.
        gfx::rect(g,ring[0]-3,ring[1]-3,ring[2]+6,ring[3]+6,ui::A1,ring[3]>=rowH-1 ? 18 : 14);
        gfx::rect(g,x,y,w,rowH,modeFocus ? ui::SURFACE2 : ui::SURFACE,16);
        float textY=y+(rowH-g.fonts[ui::F_BODY].size)/2;
        std::string value="<  "+modes[mode]+"  >";
        float vw=gfx::textWidth(g,ui::F_BODY,value);
        // Em árabe o título fica à direita e o valor à esquerda; as setas mantêm a direção do controle.
        if (i18n::rtl(lang)) {
            gfx::text(g,ui::F_BODY,modeTitle,x+w-24,textY,ui::MUTED,2);
            gfx::text(g,ui::F_BODY,value,x+24,textY,ui::TEXT);
        } else {
            gfx::text(g,ui::F_BODY,modeTitle,x+24,textY,ui::MUTED);
            gfx::text(g,ui::F_BODY,value,x+w-24-vw,textY,ui::TEXT);
        }
        y+=rowH+16;
        gfx::textBox(g,ui::F_SMALL,categoriesTitle,x,y,w,ui::MUTED);
        y+=g.fonts[ui::F_SMALL].lineH+8;
        // Categorias: grade de duas colunas com interruptores.
        bool dim=mode==OFF;
        for (unsigned c=0;c<yt::sponsorblock::CATEGORY_COUNT;++c) {
            int r=int(c)/columns, col=int(c)%columns;
            float cx=x+col*(cellW+gap), cy=y+r*(cellH+rowGap);
            bool focused=row==int(c)+1, on=categories&yt::sponsorblock::categoryBit(c);
            gfx::rect(g,cx,cy,cellW,cellH,focused ? ui::SURFACE2 : ui::SURFACE,12);
            int font=categoryFonts[c];
            gfx::textBox(g,font,categoryNames[c],cx+18,cy+(cellH-g.fonts[font].size)/2,cellW-labelPad,
                dim && !focused ? ui::MUTED : ui::TEXT);
            toggle(g,cx+cellW-44-16,cy+(cellH-24)/2,on,focused);
        }
        y+=categoryRows*(cellH+rowGap)+10;
        float creditY=ui::large ? 606 : 614;
        for (const auto& line : warning) {
            if (y+g.fonts[ui::F_SMALL].lineH>creditY-4) break;
            gfx::textBox(g,ui::F_SMALL,line,x,y,w,ui::TEXT); y+=g.fonts[ui::F_SMALL].lineH+2;
        }
        gfx::textBox(g,ui::F_SMALL,credit,x,creditY,w,ui::MUTED);
        float hx=hint(g,x,678,i18n::get(lang,K::BtnVertical),XG,i18n::get(lang,K::ChooseRow));
        if (row==0) hx=hint(g,hx,678,i18n::get(lang,K::BtnHorizontal),XG,i18n::get(lang,K::ChangeValue));
        else hx=hint(g,hx,678,"A",XA,i18n::get(lang,K::SponsorToggle));
        hint(g,hx,678,"B",XB,i18n::get(lang,K::Back));
    }
    void timeline(gfx::Gfx& g, const Playback& state, int mode, double duration, float x, float y, float w) {
        if (mode==OFF || duration<=0) return;
        for (const auto& s : state.segments) if (state.usable(s,duration)) {
            float start=x+w*float(s.start/duration), end=x+w*float(std::min(s.end,duration)/duration);
            gfx::rect(g,start,y,std::max(2.f,end-start),4,ui::alpha(ui::A2,.85f),1);
        }
    }
    void hud(gfx::Gfx& g, const Playback& state, int mode, double pos, double duration, uint64_t now, i18n::Lang lang) {
        bool undo=mode==AUTO && state.canUndo(now), skip=mode==BUTTON && bool(state.active(pos,duration));
        if (!undo && !skip) return;
        prepare(g,lang);
        float d=ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+10) : 24;
        float h=std::max(d,g.fonts[ui::F_SMALL].lineH)+24;
        float w=48+d+8+(undo ? skippedWidth+undoWidth+28 : skipWidth), x=ui::W-40-w, y=44;
        gfx::rect(g,x,y,w,h,{0,0,0,.86f},14);
        if (undo) {
            gfx::text(g,ui::F_SMALL,skippedLabel,x+20,y+(h-g.fonts[ui::F_SMALL].size)/2,ui::TEXT);
            x+=skippedWidth+28;
        }
        buttonGlyph(g,x+20,y+(h-d)/2,"Y",XY);
        gfx::text(g,ui::F_SMALL,undo ? undoLabel : skipLabel,x+20+d+8,y+(h-g.fonts[ui::F_SMALL].size)/2,ui::TEXT);
    }
};
}
