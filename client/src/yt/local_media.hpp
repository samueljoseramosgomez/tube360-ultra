#pragma once
// Vídeos baixados: um "transporte" que responde pedidos Range lendo um arquivo do disco, para o RangeFile e o
// demuxer tocarem o arquivo local pelo mesmo caminho do streaming. URL: file://<caminho>.
#include "client.hpp"
#include <atomic>
#include <cstdio>
#include <memory>

namespace yt {
struct FileTransport : Transport {
  const std::atomic_bool* external = nullptr;
  std::atomic_bool stopped{false};
  explicit FileTransport(const std::atomic_bool* cancel) : external(cancel) {}
  Response request(const string&, const string& = {}, bool = false) override { return {0, {}, "file_transport_post"}; }
  Response send(const Request& r) override {
    Response out;
    if (r.url.rfind("file://", 0) != 0) { out.error = "file_transport_url"; out.failure = Failure::HTTP; return out; }
    std::FILE* f = std::fopen(r.url.c_str() + 7, "rb");
    if (!f) { out.status = 404; out.error = "file_missing"; out.failure = Failure::HTTP; return out; }
    std::fseek(f, 0, SEEK_END);
    long long total = std::ftell(f);
    long long first = 0, last = total - 1;
    for (const auto& h : r.headers)
      if (h.rfind("Range: bytes=", 0) == 0) std::sscanf(h.c_str() + 13, "%lld-%lld", &first, &last);
    if (total <= 0 || first < 0 || first >= total) { std::fclose(f); out.status = 416; out.error = "range"; out.failure = Failure::HTTP; return out; }
    last = std::min(last, total - 1);
    out.body.resize(size_t(last - first + 1));
    std::fseek(f, long(first), SEEK_SET);
    size_t got = std::fread(out.body.data(), 1, out.body.size(), f);
    std::fclose(f);
    out.body.resize(got);
    out.status = 206;
    out.contentRange = "bytes " + std::to_string(first) + "-" + std::to_string(first + (long long)got - 1) + "/" + std::to_string(total);
    if (got != size_t(last - first + 1)) { out.error = "short_read"; out.failure = Failure::HTTP; }
    return out;
  }
  bool cancelled() const override { return stopped || (external && *external); }
  void cancel() override { stopped = true; }
};
// Escolhe o transporte pelo endereço: arquivo baixado ou HTTPS.
inline std::unique_ptr<Transport> mediaTransport(const string& url, const std::atomic_bool* cancel) {
  if (url.rfind("file://", 0) == 0) return std::make_unique<FileTransport>(cancel);
  return https(cancel);
}
}  // namespace yt
