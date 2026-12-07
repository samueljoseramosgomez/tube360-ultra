#pragma once
// Intro de abertura (Configurações → Intro al iniciar): vídeos pré-renderizados intro-1.mpg … intro-8.mpg ao lado das
// fontes. MPEG-1 1280x720 a 30 fps + MP2 estéreo 44,1 kHz com o som já em 3D binaural (feito com HRTF ao gravar),
// então toca em estéreo puro mesmo com o modo 5.1 ligado. Decodifica com o mesmo pl_mpeg do player numa thread
// própria e um stream de áudio próprio; a tela pega o quadro do relógio e envia como textura de vídeo.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace intro {

enum { OFF = 0, FIRST = 1, COUNT = 8, RANDOM = 9, CHOICES = 10 };
inline const char* const names[CHOICES] = {"off", "particles", "rings", "warp", "sweep", "orb", "tv", "bounce", "fireworks", "random"};
inline std::string file(const std::string& assets, int n) { return assets + "intro-" + std::to_string(n) + ".mpg"; }
inline int pick(int setting) { return setting == RANDOM ? FIRST + SDL_rand(COUNT) : setting; }

struct Player {
  struct Pic { double pts = 0; int w = 0, h = 0; std::vector<uint8_t> yuv; };
  plm_t* plm = nullptr;
  SDL_Thread* thread = nullptr;
  SDL_Mutex* mu = nullptr;
  SDL_AudioStream* audio = nullptr;
  std::atomic_bool stop{false}, decoded{false};
  std::deque<Pic*> ready, spare;
  uint64_t startNs = 0;
  double base = -1, lastPts = 0;
  int number = 0;
  bool sound = false;

  bool active() const { return plm != nullptr; }
  double clock() const { return startNs ? double(SDL_GetTicksNS() - startNs) / 1e9 : 0; }

  // serial: decodifica sem as fatias paralelas (o player de vídeo pode estar usando o pool global).
  bool open(const std::string& path, int n, bool withSound, bool serial) {
    close();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { SDL_Log("intro: %s não existe", path.c_str()); return false; }
    std::fseek(f, 0, SEEK_END); long size = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    uint8_t* bytes = size > 0 ? (uint8_t*)std::malloc((size_t)size) : nullptr;
    bool read = bytes && std::fread(bytes, 1, (size_t)size, f) == (size_t)size;
    std::fclose(f);
    if (!read) { std::free(bytes); SDL_Log("intro: falha ao ler %s", path.c_str()); return false; }
    plm = plm_create_with_memory(bytes, (size_t)size, 1);  // o pl_mpeg libera os bytes no plm_destroy
    if (!plm || !plm_has_headers(plm) || plm_get_num_video_streams(plm) < 1) {
      if (plm) plm_destroy(plm);
      plm = nullptr; SDL_Log("intro: %s não é MPEG-PS válido", path.c_str()); return false;
    }
    plm->video_decoder->serial = serial ? 1 : 0;
    plm_set_loop(plm, 0);
    sound = withSound && plm_get_num_audio_streams(plm) > 0;
    plm_set_audio_enabled(plm, sound ? 1 : 0);
    if (sound) {
      SDL_AudioSpec spec{SDL_AUDIO_F32, 2, plm_get_samplerate(plm)};
      audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);  // começa pausado
      if (!audio) { SDL_Log("intro: áudio %s", SDL_GetError()); sound = false; plm_set_audio_enabled(plm, 0); }
    }
    number = n; base = -1; lastPts = 0; startNs = 0;
    stop = false; decoded = false;
    mu = SDL_CreateMutex();
    thread = SDL_CreateThread(main, "intro", this);
    SDL_Log("intro: %s (%ld KB, %dx%d, som %s, %s)", path.c_str(), size >> 10, plm_get_width(plm), plm_get_height(plm),
            sound ? "sim" : "não", serial ? "serial" : "fatias");
    return true;
  }

  static int main(void* p) { player::moveToHardwareThread(2); ((Player*)p)->loop(); return 0; }
  void loop() {
    const int rate = sound ? plm_get_samplerate(plm) : 44100;
    bool videoDone = false, audioDone = !sound;
    while (!stop && !(videoDone && audioDone)) {
      bool did = false;
      // áudio meio segundo à frente; enquanto o stream está pausado (antes do 1º quadro) isso só enche a fila
      if (!audioDone && SDL_GetAudioStreamQueued(audio) < int(rate * 2 * sizeof(float) / 2)) {
        if (plm_samples_t* s = plm_decode_audio(plm)) { SDL_PutAudioStreamData(audio, s->interleaved, int(s->count * 2 * sizeof(float))); did = true; }
        else audioDone = true;
      }
      SDL_LockMutex(mu); size_t queued = ready.size(); SDL_UnlockMutex(mu);
      if (!videoDone && queued < 4) {
        if (plm_frame_t* f = plm_decode_video(plm)) { push(f); did = true; }
        else videoDone = true;
      }
      if (!did) SDL_Delay(2);
    }
    if (sound && audio) SDL_FlushAudioStream(audio);
    decoded = true;
  }
  void push(plm_frame_t* f) {
    SDL_LockMutex(mu);
    Pic* p = spare.empty() ? new Pic() : spare.back();
    if (!spare.empty()) spare.pop_back();
    SDL_UnlockMutex(mu);
    const int w = (int)f->width, h = (int)f->height, cw = (w + 1) / 2, ch = (h + 1) / 2;
    p->w = w; p->h = h; p->pts = f->time;
    p->yuv.resize((size_t)w * h + 2 * (size_t)cw * ch);
    uint8_t* dst = p->yuv.data();
    const plm_plane_t* planes[] = {&f->y, &f->cb, &f->cr};
    for (int i = 0; i < 3; ++i) {
      const int pw = i ? cw : w, ph = i ? ch : h;
      for (int y = 0; y < ph; ++y, dst += pw) std::memcpy(dst, planes[i]->data + (size_t)y * planes[i]->width, (size_t)pw);
    }
    SDL_LockMutex(mu); ready.push_back(p); SDL_UnlockMutex(mu);
  }

  // Chamado a cada quadro da tela: começa o relógio (e o som) no primeiro quadro pronto e envia o mais novo já vencido.
  void update(gfx::Gfx& g, gfx::Video& tex) {
    if (!plm) return;
    Pic* pic = nullptr;
    SDL_LockMutex(mu);
    if (!startNs && !ready.empty()) {
      startNs = SDL_GetTicksNS(); base = ready.front()->pts;
      if (audio) SDL_ResumeAudioStreamDevice(audio);
    }
    const double now = clock() + base + 0.008;
    while (!ready.empty() && ready.front()->pts <= now) { if (pic) spare.push_back(pic); pic = ready.front(); ready.pop_front(); }
    SDL_UnlockMutex(mu);
    if (!pic) return;
    if (tex.surface || tex.w != pic->w || tex.h != pic->h) { if (tex.set) gfx::videoDestroy(g, tex); gfx::videoCreate(g, tex, pic->w, pic->h); }
    gfx::videoUpload(g, tex, pic->yuv.data(), pic->yuv.size(), pic->pts);
    tex.bt709 = false; tex.fullRange = false;
    lastPts = pic->pts;
    SDL_LockMutex(mu); spare.push_back(pic); SDL_UnlockMutex(mu);
  }
  // Acabou: tudo decodificado, nada na fila e o último quadro já ficou um quadro na tela.
  bool finished() {
    if (!plm) return true;
    SDL_LockMutex(mu); bool empty = ready.empty(); SDL_UnlockMutex(mu);
    return decoded && empty && startNs && clock() + base >= lastPts + 1.0 / 30;
  }
  void setGain(float gain) { if (audio) SDL_SetAudioStreamGain(audio, std::clamp(gain, 0.f, 1.f)); }

  void close() {
    if (thread) { stop = true; SDL_WaitThread(thread, nullptr); thread = nullptr; }
    if (audio) { SDL_DestroyAudioStream(audio); audio = nullptr; }
    if (plm) { plm_destroy(plm); plm = nullptr; }
    for (Pic* p : ready) delete p;
    for (Pic* p : spare) delete p;
    ready.clear(); spare.clear();
    if (mu) { SDL_DestroyMutex(mu); mu = nullptr; }
    startNs = 0; number = 0;
  }
  ~Player() { close(); }
};

}  // namespace intro
