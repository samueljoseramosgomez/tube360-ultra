// Renderizador 2D do Tube360 em Vulkan 1.0: retângulos arredondados, imagens, texto e o quadro do vídeo (YUV).
// O mesmo código no Fedora (Mesa + janela do SDL) e no 360 (vulkan4xenon, VK_KHR_display). Só 2D: sem profundidade
// e sem pós-processamento.
#pragma once
#include <SDL3/SDL.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "decoded_video.hpp"
#include "boot_log.h"
#include "video_policy.h"
#include "board_sim.h"
#include "display_layout.hpp"
#include "text_layout.hpp"

#ifdef __XSDK__
#include "xsdk/log.h"
#include "shaders_bundle.h"
extern "C" int tube360_set_output(int height);
extern "C" int tube360_output_fixed(void);
extern "C" float tube360_output_aspect(void);
#define LOG(...) xsdk_log_write(__VA_ARGS__)
#else
#include <SDL3/SDL_vulkan.h>
#include "ui.vert.h"
#include "shape.frag.h"
#include "image.frag.h"
#include "text.frag.h"
#include "video.frag.h"
#include "island.frag.h"
#define LOG(...) (std::printf(__VA_ARGS__), std::printf("\n"), std::fflush(stdout))
#endif

#include "stb_truetype.h"

namespace gfx {
inline void (*failureScreen)(const char*)=nullptr;
[[noreturn]] inline void fail(const char* reason) { if(failureScreen)failureScreen(reason);std::exit(1); }
}
#define VK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { LOG("Vulkan falhou (%d): %s", (int)r_, #x); char detail_[256];std::snprintf(detail_,sizeof(detail_),"%d: %s",(int)r_,#x);boot_event("error","gpu.vulkan","%s",detail_);gfx::fail(detail_); } } while (0)
// Mesma falha de VK(), para um resultado que a chamada já guardou (makeSwapchain no Xbox).
#define VK_FAIL(r_,text_) do { LOG("Vulkan falhou (%d): %s", (int)(r_), text_); char detail_[256];std::snprintf(detail_,sizeof(detail_),"%d: %s",(int)(r_),text_);boot_event("error","gpu.vulkan","%s",detail_);gfx::fail(detail_); } while (0)

namespace gfx {

struct Buf { VkBuffer b = VK_NULL_HANDLE; VkDeviceMemory m = VK_NULL_HANDLE; void* map = nullptr; VkDeviceSize size = 0; };
struct Tex { VkImage img = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkDescriptorSet set = VK_NULL_HANDLE; int w = 0, h = 0; VkFormat fmt = VK_FORMAT_UNDEFINED; };
struct Vtx { float x, y, u, v, r, g, b, a, p0 = 0, p1 = 0, p2 = 0, p3 = 0; };  // p: parâmetros da forma (ui.vert)
enum Pipe { SHAPE, IMAGE, TEXT, VIDEO, ISLAND, PIPE_COUNT };
struct Cmd { Pipe pipe; VkDescriptorSet set; float params[4]; uint32_t first, count; };

struct Color { float r, g, b, a; };
inline Color rgb(unsigned hex, float a = 1) { return {((hex >> 16) & 255) / 255.f, ((hex >> 8) & 255) / 255.f, (hex & 255) / 255.f, a}; }

struct Glyph { float x0, y0, x1, y1, u0, v0, u1, v1, adv; bool arabic = false; };
struct Font { float size = 0, ascent = 0, lineH = 0; std::map<uint32_t, Glyph> glyphs; };

// Quadro do vídeo: três texturas de um canal e o descritor que liga as três.
struct Video {
  std::shared_ptr<video::Surface> surface;
  Tex y, cb, cr; VkDescriptorSet set = VK_NULL_HANDLE; Buf staging[2]; int w = 0, h = 0; bool ready = false;
  bool bt709 = false, fullRange = false;
  bool pending[2] = {false, false};
  double pts = 0;
  uint64_t copiedNs = 0;
};

struct Gfx {
  float scale = 1, scaleX = 1, insetX = 0, insetY = 0;
  float shiftX = 0, shiftY = 0, fade = 1;  // 6.2: deslocamento e opacidade de um grupo (transições); custa uma soma por vértice
  VkInstance inst; VkPhysicalDevice phys; VkDevice dev; VkQueue queue; uint32_t family = 0;
  VkSurfaceKHR surface; VkSwapchainKHR swap = VK_NULL_HANDLE; VkFormat format; VkExtent2D extent;
  std::vector<VkImage> images; std::vector<VkImageView> views; std::vector<VkFramebuffer> fbs;
  VkRenderPass pass; VkDescriptorSetLayout texLayout, vidLayout; VkPipelineLayout texPL, vidPL;
  VkPipeline pipes[PIPE_COUNT]; VkDescriptorPool pool; VkSampler sampler;
  VkCommandPool cmdPool; VkCommandBuffer cbs[2]; VkFence fences[2]; VkSemaphore acqs[2], rends[2];
  Buf vbuf[2]; uint32_t vcap = 80000; VkPhysicalDeviceMemoryProperties memProps;
  std::shared_ptr<video::Surface> retained[2];
  bool bootFrame = true, outputRejected = false;
  bool outOfDate = false;  // PC: janela minimizada/redimensionada; o swapchain é recriado no próximo quadro
  unsigned simFrameDelay = 0;
  int fi = 0; uint32_t img = 0; bool readback = false;
  std::vector<Vtx> verts; std::vector<Cmd> cmds;
  uint32_t droppedVerts = 0, frameCmds = 0, frameVerts = 0;  // estatística do quadro (log de desempenho)
  Tex white, atlas, arabicAtlas; std::vector<Font> fonts;
  uint32_t fontGeneration = 1;  // muda quando as fontes são refeitas: GlyphRun antigos ficam inválidos
  std::string fontDir; std::vector<std::string> fontFiles;
  bool arabicAttempted = false, rtlText = false;
  textlayout::PreparedCache textCache; textlayout::FitCache fitCache;
  uint64_t fontRevision = 0;
  Video* video = nullptr;
  float videoFilter[2] = {};
  float pixelAspect = 1; // largura/altura física de um pixel do framebuffer; != 1 em 5:4 e em 16:9 anamórfico (outputAspect)
  SDL_Window* win = nullptr;
  float clip[4] = {-1e9f, -1e9f, 1e9f, 1e9f};
  int videoMetrics = 0;
  VkQueryPool videoQueries = VK_NULL_HANDLE;
  double timestampNs = 0;
  uint64_t timestampMask = UINT64_MAX;
  struct VideoSample { bool pending = false; double pts = 0, copyMs = 0; int w = 0, h = 0; } samples[2];
  uint64_t uploadAt = 0, uploadCount = 0, uploadBytes = 0, uploadNs = 0, uploadMaxNs = 0, submitNs = 0, presentNs = 0;
  uint64_t fenceNs = 0, acquireNs = 0, recordNs = 0, directCount = 0;
  // Cor com que o quadro começa (limpeza do eDRAM, grátis): substitui retângulos de tela cheia de fundo, que a
  // 1080p custariam ~2 milhões de pixels sombreados cada. Pode mudar durante o quadro; vale no fim (end).
  Color clearColor{0.055f, 0.055f, 0.063f, 1};
  // Monitor de rendimento: tempo de GPU do quadro (marcas no começo e no fim do comando), só com o monitor ligado.
  VkQueryPool frameQueries = VK_NULL_HANDLE; bool monitor = false, framePending[2] = {false, false}; double gpuFrameMs = -1;
};

inline Gfx* emergencyGraphics=nullptr;
inline void closeForEmergency() {
  auto* g=emergencyGraphics;emergencyGraphics=nullptr;if(!g)return;
  boot_event("begin","gpu.cleanup","returning GPU for emergency screen");
  if(g->dev){vkDeviceWaitIdle(g->dev);if(g->swap)vkDestroySwapchainKHR(g->dev,g->swap,nullptr);vkDestroyDevice(g->dev,nullptr);g->dev=VK_NULL_HANDLE;}
  if(g->inst){if(g->surface)vkDestroySurfaceKHR(g->inst,g->surface,nullptr);vkDestroyInstance(g->inst,nullptr);g->inst=VK_NULL_HANDLE;}
#ifndef __XSDK__
  if(g->win){SDL_DestroyWindow(g->win);g->win=nullptr;}
#endif
  boot_event("end","gpu.cleanup","returned");
}
inline uint32_t memType(Gfx& g, uint32_t bits, VkMemoryPropertyFlags want) {
  for (uint32_t i = 0; i < g.memProps.memoryTypeCount; i++)
    if ((bits & (1u << i)) && (g.memProps.memoryTypes[i].propertyFlags & want) == want) return i;
  LOG("sem tipo de memória para 0x%x", (unsigned)bits); fail("GPU memory type");
}

// cached: memória com cache da CPU (no 360 o tipo 1 do vulkan4xenon), para o que a CPU copia todo quadro.
inline Buf makeBuf(Gfx& g, VkDeviceSize size, VkBufferUsageFlags usage, bool cached = false) {
  Buf b; b.size = size;
  VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size; bi.usage = usage; bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  VK(vkCreateBuffer(g.dev, &bi, nullptr, &b.b));
  VkMemoryRequirements req; vkGetBufferMemoryRequirements(g.dev, b.b, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = req.size;
  VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  bool hasCached = false;
  for (uint32_t i = 0; i < g.memProps.memoryTypeCount; i++)
    if ((req.memoryTypeBits & (1u << i)) && (g.memProps.memoryTypes[i].propertyFlags & (want | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) == (want | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) hasCached = true;
  if (cached && hasCached) want |= VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
  ai.memoryTypeIndex = memType(g, req.memoryTypeBits, want);
  VK(vkAllocateMemory(g.dev, &ai, nullptr, &b.m)); VK(vkBindBufferMemory(g.dev, b.b, b.m, 0));
  VK(vkMapMemory(g.dev, b.m, 0, size, 0, &b.map));
  return b;
}
inline void freeBuf(Gfx& g, Buf& b) { if (b.b) { vkDestroyBuffer(g.dev, b.b, nullptr); vkFreeMemory(g.dev, b.m, nullptr); } b = Buf{}; }

template <class F> inline void oneShot(Gfx& g, F&& rec) {
  VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ai.commandPool = g.cmdPool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
  VkCommandBuffer c; VK(vkAllocateCommandBuffers(g.dev, &ai, &c));
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK(vkBeginCommandBuffer(c, &bi)); rec(c); VK(vkEndCommandBuffer(c));
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &c;
  VK(vkQueueSubmit(g.queue, 1, &si, VK_NULL_HANDLE)); VK(vkQueueWaitIdle(g.queue));
  vkFreeCommandBuffers(g.dev, g.cmdPool, 1, &c);
}

inline void barrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags ds) {
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.oldLayout = from; b.newLayout = to; b.srcAccessMask = sa; b.dstAccessMask = da;
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  vkCmdPipelineBarrier(c, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
}

inline VkDescriptorSet allocSet(Gfx& g, VkDescriptorSetLayout layout) {
  VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO}; da.descriptorPool = g.pool; da.descriptorSetCount = 1; da.pSetLayouts = &layout;
  VkDescriptorSet s; VK(vkAllocateDescriptorSets(g.dev, &da, &s)); return s;
}
inline void bindImage(Gfx& g, VkDescriptorSet set, uint32_t binding, VkImageView view, VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
  VkDescriptorImageInfo di{g.sampler, view, layout};
  VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; wr.dstSet = set; wr.dstBinding = binding; wr.descriptorCount = 1;
  wr.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; wr.pImageInfo = &di;
  vkUpdateDescriptorSets(g.dev, 1, &wr, 0, nullptr);
}

// Imagem amostrada vazia (layout de leitura), com descritor próprio quando withSet.
inline Tex makeImage(Gfx& g, int w, int h, VkFormat fmt, bool withSet) {
  Tex t; t.w = w; t.h = h; t.fmt = fmt;
  VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ii.imageType = VK_IMAGE_TYPE_2D; ii.format = fmt; ii.extent = {(uint32_t)w, (uint32_t)h, 1};
  ii.mipLevels = 1; ii.arrayLayers = 1; ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL;
  ii.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VK(vkCreateImage(g.dev, &ii, nullptr, &t.img));
  VkMemoryRequirements req; vkGetImageMemoryRequirements(g.dev, t.img, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ai.allocationSize = req.size; ai.memoryTypeIndex = memType(g, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  VK(vkAllocateMemory(g.dev, &ai, nullptr, &t.mem)); VK(vkBindImageMemory(g.dev, t.img, t.mem, 0));
  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = t.img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = fmt; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  VK(vkCreateImageView(g.dev, &vi, nullptr, &t.view));
  oneShot(g, [&](VkCommandBuffer c) {
    barrier(c, t.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
  });
  if (withSet) { t.set = allocSet(g, g.texLayout); bindImage(g, t.set, 0, t.view); }
  return t;
}

// Copia pixels (tamanho exato da imagem) para a imagem já criada, esperando a GPU (uso: carga de miniatura e fonte).
inline void upload(Gfx& g, Tex& t, const void* data, size_t bytes) {
  Buf st = makeBuf(g, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT); std::memcpy(st.map, data, bytes);
  oneShot(g, [&](VkCommandBuffer c) {
    barrier(c, t.img, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy r{}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {(uint32_t)t.w, (uint32_t)t.h, 1};
    vkCmdCopyBufferToImage(c, st.b, t.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r);
    barrier(c, t.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
  });
  freeBuf(g, st);
}

inline VkShaderModule shader(Gfx& g, const uint32_t* code, size_t bytes) {
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = bytes; ci.pCode = code;
  VkShaderModule m; VK(vkCreateShaderModule(g.dev, &ci, nullptr, &m)); return m;
}

inline VkPipeline makePipeline(Gfx& g, Pipe which) {
#ifdef __XSDK__
  VkShaderModule vs = shader(g, ui_vert_spirv, UI_VERT_SPIRV_BYTES);
  VkShaderModule fs = which == SHAPE ? shader(g, shape_frag_spirv, SHAPE_FRAG_SPIRV_BYTES) : which == IMAGE ? shader(g, image_frag_spirv, IMAGE_FRAG_SPIRV_BYTES)
                    : which == TEXT ? shader(g, text_frag_spirv, TEXT_FRAG_SPIRV_BYTES) : which == VIDEO ? shader(g, video_frag_spirv, VIDEO_FRAG_SPIRV_BYTES)
                    : shader(g, island_frag_spirv, ISLAND_FRAG_SPIRV_BYTES);
#else
  VkShaderModule vs = shader(g, ui_vert, sizeof(ui_vert));
  VkShaderModule fs = which == SHAPE ? shader(g, shape_frag, sizeof(shape_frag)) : which == IMAGE ? shader(g, image_frag, sizeof(image_frag))
                    : which == TEXT ? shader(g, text_frag, sizeof(text_frag)) : which == VIDEO ? shader(g, video_frag, sizeof(video_frag))
                    : shader(g, island_frag, sizeof(island_frag));
#endif
  VkPipelineShaderStageCreateInfo st[2]{};
  st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main";
  st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs; st[1].pName = "main";
  VkVertexInputBindingDescription bind{0, sizeof(Vtx), VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription attrs[4] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32_SFLOAT, 8}, {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16},
                                                {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32}};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bind; vi.vertexAttributeDescriptionCount = 4; vi.pVertexAttributeDescriptions = attrs;
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkViewport vp{0, 0, (float)g.extent.width, (float)g.extent.height, 0, 1}; VkRect2D sc{{0, 0}, g.extent};
  VkPipelineViewportStateCreateInfo vps{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vps.viewportCount = 1; vps.pViewports = &vp; vps.scissorCount = 1; vps.pScissors = &sc;
  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
  rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1;
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
  VkPipelineColorBlendAttachmentState cb{}; cb.colorWriteMask = 0xF;
  cb.blendEnable = which == VIDEO ? VK_FALSE : VK_TRUE;
  cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; cb.colorBlendOp = VK_BLEND_OP_ADD;
  cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; cb.alphaBlendOp = VK_BLEND_OP_ADD;
  VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cbs.attachmentCount = 1; cbs.pAttachments = &cb;
  VkDynamicState dyn[] = {VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dy.dynamicStateCount = 1; dy.pDynamicStates = dyn;
  VkGraphicsPipelineCreateInfo pi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
  pi.stageCount = 2; pi.pStages = st; pi.pVertexInputState = &vi; pi.pInputAssemblyState = &ia; pi.pViewportState = &vps; pi.pRasterizationState = &rs;
  pi.pMultisampleState = &ms; pi.pDepthStencilState = &ds; pi.pColorBlendState = &cbs; pi.pDynamicState = &dy;
  pi.layout = (which == VIDEO || which == ISLAND) ? g.vidPL : g.texPL; pi.renderPass = g.pass;
  VkPipeline p; VK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &pi, nullptr, &p));
  vkDestroyShaderModule(g.dev, vs, nullptr); vkDestroyShaderModule(g.dev, fs, nullptr);
  return p;
}

#ifdef __XSDK__
inline VkSurfaceKHR displaySurface(Gfx& g) {
  uint32_t count = 1; VkDisplayPropertiesKHR display; VK(vkGetPhysicalDeviceDisplayPropertiesKHR(g.phys, &count, &display));
  count = 1; VkDisplayModePropertiesKHR mode; VK(vkGetDisplayModePropertiesKHR(g.phys, display.display, &count, &mode));
  LOG("tela: %ux%u a %u mHz", (unsigned)mode.parameters.visibleRegion.width, (unsigned)mode.parameters.visibleRegion.height, (unsigned)mode.parameters.refreshRate);
  VkDisplaySurfaceCreateInfoKHR si{VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR};
  si.displayMode = mode.displayMode; si.planeIndex = 0; si.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  si.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR; si.imageExtent = mode.parameters.visibleRegion;
  VkSurfaceKHR s; VK(vkCreateDisplayPlaneSurfaceKHR(g.inst, &si, nullptr, &s)); return s;
}
#endif

// ---------------------------------------------------------------- fonte (stb_truetype, atlas de um canal)
inline void quiesce(Gfx& g,const char* reason) {
  boot_event("begin","settings.gpu-idle","reason=%s",reason);
  VK(vkDeviceWaitIdle(g.dev));
  boot_event("end","settings.gpu-idle","GPU stopped");
  boot_event("begin","settings.commands-reset","discard completed command references before retiring resources");
  VK(vkResetCommandPool(g.dev,g.cmdPool,0));
  for(auto& held:g.retained)held.reset();
  boot_event("end","settings.commands-reset","ready");
}
struct FontSpec { const char* file; float px; };
// Atlas de letras em cache (cache-fonts.bin ao lado do app): no próximo arranque as fontes não são rasterizadas de
// novo. A chave inclui arquivos, tamanhos de arquivo, tamanhos de letra, escala da tela e faixas; mudou algo, refaz.
// Pixels em RLE simples (o atlas é quase todo zero): [zeros varint][literais varint][bytes].
namespace fontcache {
inline void varint(std::string& o, uint64_t v) { while (v >= 0x80) { o += char(0x80 | (v & 0x7f)); v >>= 7; } o += char(v); }
inline bool readVarint(const std::string& s, size_t& i, uint64_t& v) {
  v = 0; for (int sh = 0; i < s.size() && sh < 64; sh += 7) { uint8_t b = uint8_t(s[i++]); v |= uint64_t(b & 0x7f) << sh; if (!(b & 0x80)) return true; }
  return false;
}
inline std::string key(const std::string& dir, const std::vector<FontSpec>& specs, float scale, int aw, int ah) {
  std::string k = "v1|" + std::to_string(scale) + "|" + std::to_string(aw) + "x" + std::to_string(ah);
  for (const auto& s : specs) {
    long n = -1;
    if (std::FILE* f = std::fopen((dir + s.file).c_str(), "rb")) { std::fseek(f, 0, SEEK_END); n = std::ftell(f); std::fclose(f); }
    k += "|" + std::string(s.file) + ":" + std::to_string(n) + ":" + std::to_string(s.px);
  }
  return k;
}
inline bool load(const std::string& path, const std::string& k, std::vector<Font>& fonts, std::vector<unsigned char>& pix) {
  std::FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return false;
  std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
  std::string s; if (n <= 0 || n > 64L * 1024 * 1024) { std::fclose(f); return false; }
  s.resize(size_t(n)); bool ok = std::fread(s.data(), 1, s.size(), f) == s.size(); std::fclose(f);
  if (!ok) return false;
  size_t i = 0; uint64_t v = 0;
  if (!readVarint(s, i, v) || v != k.size() || i + v > s.size() || s.compare(i, v, k) != 0) return false;
  i += v;
  uint64_t count; if (!readVarint(s, i, count) || count > 64) return false;
  std::vector<Font> out(count);
  for (auto& font : out) {
    float m[3]; if (i + sizeof m > s.size()) return false; std::memcpy(m, s.data() + i, sizeof m); i += sizeof m;
    font.size = m[0]; font.ascent = m[1]; font.lineH = m[2];
    uint64_t glyphs; if (!readVarint(s, i, glyphs) || glyphs > 100000) return false;
    for (uint64_t gi = 0; gi < glyphs; ++gi) {
      uint32_t cp; Glyph gl; if (i + 4 + 9 * 4 > s.size()) return false;
      std::memcpy(&cp, s.data() + i, 4); i += 4;
      float fv[9]; std::memcpy(fv, s.data() + i, sizeof fv); i += sizeof fv;
      gl = {fv[0], fv[1], fv[2], fv[3], fv[4], fv[5], fv[6], fv[7], fv[8]};
      font.glyphs[cp] = gl;
    }
  }
  size_t p = 0;
  while (i < s.size() && p < pix.size()) {
    uint64_t zeros, lits; if (!readVarint(s, i, zeros) || !readVarint(s, i, lits)) return false;
    if (p + zeros + lits > pix.size() || i + lits > s.size()) return false;
    std::memset(pix.data() + p, 0, zeros); p += zeros;
    std::memcpy(pix.data() + p, s.data() + i, lits); p += lits; i += lits;
  }
  if (p != pix.size()) return false;
  fonts = std::move(out);
  return true;
}
inline void save(const std::string& path, const std::string& k, const std::vector<Font>& fonts, const std::vector<unsigned char>& pix) {
  std::string o; varint(o, k.size()); o += k; varint(o, fonts.size());
  for (const auto& font : fonts) {
    float m[3] = {font.size, font.ascent, font.lineH}; o.append(reinterpret_cast<const char*>(m), sizeof m);
    varint(o, font.glyphs.size());
    for (const auto& [cp, gl] : font.glyphs) {
      o.append(reinterpret_cast<const char*>(&cp), 4);
      float fv[9] = {gl.x0, gl.y0, gl.x1, gl.y1, gl.u0, gl.v0, gl.u1, gl.v1, gl.adv};
      o.append(reinterpret_cast<const char*>(fv), sizeof fv);
    }
  }
  for (size_t p = 0; p < pix.size();) {
    size_t z = p; while (z < pix.size() && !pix[z]) ++z;
    size_t l = z; while (l < pix.size() && (pix[l] || (l + 1 < pix.size() && pix[l + 1]) || (l + 2 < pix.size() && pix[l + 2]))) ++l;
    varint(o, z - p); varint(o, l - z); o.append(reinterpret_cast<const char*>(pix.data() + z), l - z); p = l;
  }
  std::string tmp = path + ".tmp";
  std::FILE* f = std::fopen(tmp.c_str(), "wb"); if (!f) return;
  bool ok = std::fwrite(o.data(), 1, o.size(), f) == o.size(); ok = std::fclose(f) == 0 && ok;
  if (ok) { std::remove(path.c_str()); ok = std::rename(tmp.c_str(), path.c_str()) == 0; }
  if (!ok) std::remove(tmp.c_str());
}
}  // namespace fontcache
inline bool loadFonts(Gfx& g, const std::string& dir, const std::vector<FontSpec>& specs) {
  ++g.fontGeneration;
  if(tube360_board_sim_step(TUBE360_SIM_FONTS))return false;
  boot_event("begin","fonts.pack","build replacement without retiring the current atlas");
  std::vector<Font> fonts;
  std::vector<std::string> fontFiles;
  const int AW = 2048, AH = g.scale > 1 ? 4096 : 2048;
  std::vector<unsigned char> pix((size_t)AW * AH, 0);
  for (auto& s : specs) fontFiles.push_back(s.file);
  const std::string cacheKey = fontcache::key(dir, specs, g.scale, AW, AH) + "|ranges1", cachePath = dir + "cache-fonts.bin";
  uint64_t cacheBegan = SDL_GetTicks();
  bool fromCache = fontcache::load(cachePath, cacheKey, fonts, pix);
  if (fromCache) boot_event("end","fonts.cache","atlas %dx%d lido do disco em %llu ms",AW,AH,(unsigned long long)(SDL_GetTicks()-cacheBegan));
  if (!fromCache) {
  fontFiles.clear();
  stbtt_pack_context pc;
  if (!stbtt_PackBegin(&pc, pix.data(), AW, AH, 0, 1, nullptr)) return false;
  std::map<std::string, std::vector<unsigned char>> files;
  const int ranges[][2] = {{32, 126}, {160, 255}, {0x2010, 0x2026}, {0x2190, 0x2193}, {0x25B6, 0x25C0}};
  for (auto& s : specs) {
    fontFiles.push_back(s.file);
    auto& data = files[s.file];
    if (data.empty()) {
      boot_event("begin","fonts.read","file=%s",s.file);
      FILE* f = std::fopen((dir + s.file).c_str(), "rb");
      if (!f) { stbtt_PackEnd(&pc); LOG("fonte ausente: %s%s", dir.c_str(), s.file); return false; }
      std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
      if(n<12 || n>16*1024*1024){std::fclose(f);stbtt_PackEnd(&pc);return false;}
      data.resize((size_t)n); size_t got = std::fread(data.data(), 1, data.size(), f); std::fclose(f);
      boot_event("end","fonts.read","file=%s bytes=%zu expected=%zu",s.file,got,data.size());
      if (got != data.size()) {stbtt_PackEnd(&pc);return false;}
    }
    stbtt_fontinfo info; if(!stbtt_InitFont(&info, data.data(), 0)){stbtt_PackEnd(&pc);return false;}
    int asc, desc, gap; stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    float scale = stbtt_ScaleForPixelHeight(&info, s.px);
    Font font; font.size = s.px; font.ascent = asc * scale; font.lineH = (asc - desc + gap) * scale;
    for (auto& r : ranges) {
      int n = r[1] - r[0] + 1;
      std::vector<stbtt_packedchar> pcs((size_t)n);
      if (!stbtt_PackFontRange(&pc, data.data(), 0, s.px * g.scale, r[0], n, pcs.data())) { stbtt_PackEnd(&pc); LOG("atlas de fontes cheio"); return false; }
      for (int i = 0; i < n; i++) {
        auto& q = pcs[(size_t)i];
        if (!stbtt_FindGlyphIndex(&info,r[0]+i) || (q.x1 == 0 && q.y1 == 0 && q.xadvance == 0)) continue;
        font.glyphs[(uint32_t)(r[0] + i)] = {q.xoff / g.scale, q.yoff / g.scale, q.xoff2 / g.scale, q.yoff2 / g.scale, q.x0 / (float)AW, q.y0 / (float)AH, q.x1 / (float)AW, q.y1 / (float)AH, q.xadvance / g.scale};
      }
    }
    fonts.push_back(std::move(font));
  }
  stbtt_PackEnd(&pc);
  boot_event("end","fonts.pack","ready; fonts=%zu, %llu ms",fonts.size(),(unsigned long long)(SDL_GetTicks()-cacheBegan));
  fontcache::save(cachePath, cacheKey, fonts, pix);
  }
  quiesce(g,"font atlas replacement");
  boot_event("begin","fonts.upload","atlas=%dx%d",AW,AH);
  Tex next = makeImage(g, AW, AH, VK_FORMAT_R8_UNORM, true);
  upload(g, next, pix.data(), pix.size());
  boot_event("end","fonts.upload","ready");
  boot_event("begin","fonts.retire","old atlas after idle and replacement upload");
  if(g.atlas.img) {
    VK(vkFreeDescriptorSets(g.dev,g.pool,1,&g.atlas.set));
    vkDestroyImageView(g.dev,g.atlas.view,nullptr);vkDestroyImage(g.dev,g.atlas.img,nullptr);vkFreeMemory(g.dev,g.atlas.mem,nullptr);
  }
  if(g.arabicAtlas.img) {
    VK(vkFreeDescriptorSets(g.dev,g.pool,1,&g.arabicAtlas.set));
    vkDestroyImageView(g.dev,g.arabicAtlas.view,nullptr);vkDestroyImage(g.dev,g.arabicAtlas.img,nullptr);vkFreeMemory(g.dev,g.arabicAtlas.mem,nullptr);
    g.arabicAtlas={};
  }
  g.textCache={};g.fitCache={};g.fontDir=dir;g.fontFiles=std::move(fontFiles);g.arabicAttempted=false;
  g.atlas=next;g.fonts=std::move(fonts);++g.fontRevision;
  boot_event("end","fonts.retire","revision=%llu",(unsigned long long)g.fontRevision);
  return true;
}

// O atlas extra só existe se uma string árabe for medida/desenhada, em qualquer idioma.
inline bool loadArabic(Gfx& g) {
  if (g.arabicAttempted) return g.arabicAtlas.img != VK_NULL_HANDLE;
  g.arabicAttempted = true;
  const int AW = g.scale > 1 ? 4096 : 2048, AH = 4096;
  std::vector<unsigned char> pix((size_t)AW * AH, 0);
  stbtt_pack_context pc;
  if (!stbtt_PackBegin(&pc, pix.data(), AW, AH, 0, 1, nullptr)) return false;
  std::map<std::string, std::vector<unsigned char>> files;
  std::vector<std::map<uint32_t,Glyph>> additions(g.fonts.size());
  size_t glyphCount=0, fileBytes=0;
  for (size_t fi=0;fi<g.fonts.size();++fi) {
    std::string file=g.fontFiles[fi]; file.replace(0,6,"noto-sans-arabic-");
    auto& data=files[file];
    if (data.empty()) {
      FILE* f=std::fopen((g.fontDir+file).c_str(),"rb");
      if (!f) { stbtt_PackEnd(&pc); LOG("Arabic font missing: %s. Copy all inter-*.ttf and noto-sans-arabic-*.ttf beside default.xex and tube360.xex.",file.c_str()); return false; }
      std::fseek(f,0,SEEK_END); long n=std::ftell(f); std::fseek(f,0,SEEK_SET);
      if (n<=0 || n>4*1024*1024) { std::fclose(f); stbtt_PackEnd(&pc); return false; }
      data.resize((size_t)n); size_t got=std::fread(data.data(),1,data.size(),f); std::fclose(f);
      if (got!=data.size()) { stbtt_PackEnd(&pc); return false; } fileBytes+=data.size();
    }
    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info,data.data(),0)) { stbtt_PackEnd(&pc); return false; }
    std::vector<int> cps;
    // Formas contextuais, lam-alef e ligaduras de palavras recebidas prontas (Allah etc.).
    const int ranges[][2]={{0x600,0x6FF},{0x750,0x77F},{0x8A0,0x8FF},{0xFB50,0xFBFF},{0xFDF0,0xFDFF},{0xFE70,0xFEFC}};
    for (const auto& r:ranges) for (int cp=r[0];cp<=r[1];++cp)
      if (stbtt_FindGlyphIndex(&info,cp)) cps.push_back(cp);
    std::vector<stbtt_packedchar> pcs(cps.size());
    // Noto tem ascendente/descendente maiores: 1,60 aproxima a altura visual da Inter.
    stbtt_pack_range range{}; range.font_size=g.fonts[fi].size*g.scale*1.60f;
    range.array_of_unicode_codepoints=cps.data(); range.num_chars=(int)cps.size(); range.chardata_for_range=pcs.data();
    if (!stbtt_PackFontRanges(&pc,data.data(),0,&range,1)) { stbtt_PackEnd(&pc); LOG("Arabic font atlas full"); return false; }
    for (size_t i=0;i<cps.size();++i) {
      auto& q=pcs[i];
      additions[fi][(uint32_t)cps[i]]={q.xoff/g.scale,q.yoff/g.scale,q.xoff2/g.scale,q.yoff2/g.scale,
        q.x0/(float)AW,q.y0/(float)AH,q.x1/(float)AW,q.y1/(float)AH,q.xadvance/g.scale,true};
    }
    glyphCount+=cps.size();
  }
  stbtt_PackEnd(&pc);
  g.arabicAtlas=makeImage(g,AW,AH,VK_FORMAT_R8_UNORM,true);
  upload(g,g.arabicAtlas,pix.data(),pix.size());
  for (size_t i=0;i<g.fonts.size();++i) g.fonts[i].glyphs.merge(additions[i]);
  LOG("Arabic fonts: %u glyphs, atlas %dx%d = %u bytes GPU; temporary pixels %u + TTF %u bytes",(unsigned)glyphCount,AW,AH,(unsigned)pix.size(),(unsigned)pix.size(),(unsigned)fileBytes);
  return true;
}
inline uint32_t utf8(const std::string& s, size_t& i) { return textlayout::decode(s,i); }
inline const textlayout::Prepared& preparedText(Gfx& g,int font,const std::string& s) {
  return g.textCache.get(font,s,[&](uint32_t cp){
    if(textlayout::arabic(cp))loadArabic(g);
    return g.fonts[(size_t)font].glyphs.count(cp)!=0;
  });
}
inline const textlayout::Line& visualLine(Gfx& g,const std::string& s,int font=0) {
  return preparedText(g,font,s).visual;
}
inline const Glyph* glyph(const Font& f, uint32_t cp) {
  auto it=f.glyphs.find(cp);
  return it==f.glyphs.end()?nullptr:&it->second;
}

inline float textWidth(Gfx& g, int font, const std::string& s, float track = 0) {
  const Font& f = g.fonts[(size_t)font]; float w = 0; int n = 0;
  const auto& line=visualLine(g,s,font);
  for (auto cp:line.glyphs) { const Glyph* gl=glyph(f,cp); if (gl && !textlayout::mark(cp)) { w+=gl->adv; n++; } }
  return w + (line.hasArabic ? 0 : track) * std::max(0,n-1);
}

// Corta com reticências para caber em maxW.
inline std::string ellipsize(Gfx& g, int font, const std::string& s, float maxW) {
  if (const auto* fit=g.fitCache.find(font,s,maxW,-1)) return fit->shortened;
  // Uma cópia no miss evita referências ao cache durante as tentativas de corte.
  std::string logical=preparedText(g,font,s).logical;
  auto save=[&](std::string out) {
    textlayout::Fit fit;fit.font=font;fit.width=maxW;fit.maxLines=-1;fit.shortened=std::move(out);
    return g.fitCache.save(s,std::move(fit)).shortened;
  };
  if (maxW<=0 || logical.empty()) return save("");
  if (textWidth(g,font,logical)<=maxW) return save(std::move(logical));
  if (textWidth(g,font,"…")>maxW) return save("");
  // Busca na ordem lógica e mede novamente as formas da borda; não corta UTF-8/harakat.
  std::vector<size_t> ends;
  for (size_t i=0;i<logical.size();) { size_t at=i; auto cp=utf8(logical,i); if (!textlayout::mark(cp)) ends.push_back(at); }
  ends.push_back(logical.size());
  size_t lo=0,hi=ends.size()-1;
  while (lo<hi) { size_t m=(lo+hi+1)/2; if (textWidth(g,font,logical.substr(0,ends[m])+"…")<=maxW) lo=m; else hi=m-1; }
  std::string out=logical.substr(0,ends[lo]); while (!out.empty() && out.back()==' ') out.pop_back();
  return save(out+"…");
}

// Quebra em até maxLines linhas; a última leva reticências se sobrar texto.
inline const std::vector<std::string>& wrap(Gfx& g, int font, const std::string& s, float maxW, int maxLines) {
  if (const auto* fit=g.fitCache.find(font,s,maxW,maxLines)) return fit->lines;
  auto save=[&](std::vector<std::string> lines) -> const std::vector<std::string>& {
    textlayout::Fit fit; fit.font=font; fit.width=maxW; fit.maxLines=maxLines; fit.lines=std::move(lines);
    return g.fitCache.save(s,std::move(fit)).lines;
  };
  if (maxLines<=0 || maxW<=0) return save({});
  if (maxLines==1) return save({ellipsize(g,font,s,maxW)});
  std::string logical=preparedText(g,font,s).logical;
  std::vector<std::string> words, lines; std::string cur;
  for (char c : logical) { if (c == ' ') { if (!cur.empty()) words.push_back(cur); cur.clear(); } else cur += c; }
  if (!cur.empty()) words.push_back(cur);
  std::string line;
  for (size_t i = 0; i < words.size(); i++) {
    std::string tryLine = line.empty() ? words[i] : line + " " + words[i];
    if (textWidth(g, font, tryLine) <= maxW || line.empty()) { line = tryLine; continue; }
    lines.push_back(ellipsize(g,font,line,maxW)); line = words[i];
    if ((int)lines.size() == maxLines - 1) {
      std::string rest = line; for (size_t k = i + 1; k < words.size(); k++) rest += " " + words[k];
      lines.push_back(ellipsize(g, font, rest, maxW)); return save(std::move(lines));
    }
  }
  if (!line.empty()) lines.push_back(ellipsize(g, font, line, maxW));
  return save(std::move(lines));
}

// ---------------------------------------------------------------- lista de desenho
inline void push(Gfx& g, Pipe p, VkDescriptorSet set, const float params[4], const Vtx* v, int n) {
  if (g.verts.size() + (size_t)n > g.vcap) { ++g.droppedVerts; return; }
  // Formas pequenas usam o sombreador unificado do texto (ignora a textura) e seguem no mesmo desenho do texto ao
  // redor. Formas grandes (área do quad acima de ~200x200 px) ficam no shape.frag, só retângulo: o unificado calcula
  // texto + retângulo + anel em cada pixel, caro demais para fundos, brilhos e véus de tela cheia. Anéis (w < 0)
  // sempre vão para o unificado.
  if (p == SHAPE && (params[3] < -0.5f || params[0] * params[1] < 40000.f)) {
    p = TEXT; set = !g.cmds.empty() && g.cmds.back().pipe == TEXT ? g.cmds.back().set : g.atlas.set;
  }
  // Forma, imagem e texto levam os parâmetros no vértice: tamanhos diferentes continuam no mesmo desenho.
  bool perVertex = p == SHAPE || p == IMAGE || p == TEXT;
  bool merge = !g.cmds.empty() && g.cmds.back().pipe == p && g.cmds.back().set == set &&
               (perVertex || std::memcmp(g.cmds.back().params, params, 16) == 0) && g.cmds.back().first + g.cmds.back().count == g.verts.size();
  if (!merge) { Cmd c{p, set, {params[0], params[1], params[2], params[3]}, (uint32_t)g.verts.size(), 0}; g.cmds.push_back(c); }
  const bool fadeOk = g.fade < 1 && (p == SHAPE || p == IMAGE || p == TEXT);  // no vídeo e na ilha a cor do vértice são coeficientes
  for (int i=0;i<n;++i) {
    Vtx pixel=v[i]; pixel.x=(pixel.x+g.shiftX)*g.scaleX+g.insetX; pixel.y=(pixel.y+g.shiftY)*g.scale+g.insetY;
    if (fadeOk) pixel.a *= g.fade;
    pixel.p0=params[0]; pixel.p1=params[1]; pixel.p2=params[2]; pixel.p3=params[3]; g.verts.push_back(pixel);
  }
  g.cmds.back().count += (uint32_t)n;
}

// Desloca e esmaece tudo o que for desenhado enquanto existir (aninha: soma o deslocamento, multiplica a opacidade).
struct Shift {
  Gfx& g; float ox, oy, of;
  Shift(Gfx& gg, float dx, float dy, float a = 1) : g(gg), ox(gg.shiftX), oy(gg.shiftY), of(gg.fade) {
    g.shiftX += std::round(dx); g.shiftY += std::round(dy); g.fade *= std::clamp(a, 0.f, 1.f);
  }
  ~Shift() { g.shiftX = ox; g.shiftY = oy; g.fade = of; }
  Shift(const Shift&) = delete; Shift& operator=(const Shift&) = delete;
};

inline void quad(Gfx& g, Pipe p, VkDescriptorSet set, const float params[4], float x, float y, float w, float h, Color c, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
  Vtx v[6] = {{x, y, u0, v0, c.r, c.g, c.b, c.a}, {x + w, y, u1, v0, c.r, c.g, c.b, c.a}, {x + w, y + h, u1, v1, c.r, c.g, c.b, c.a},
              {x, y, u0, v0, c.r, c.g, c.b, c.a}, {x + w, y + h, u1, v1, c.r, c.g, c.b, c.a}, {x, y + h, u0, v1, c.r, c.g, c.b, c.a}};
  push(g, p, set, params, v, 6);
}

// Retângulo com cor por canto (degradê): c0 em cima à esquerda, c1 em cima à direita, c2 embaixo à direita, c3 embaixo à esquerda.
inline void rectGrad(Gfx& g, float x, float y, float w, float h, Color c0, Color c1, Color c2, Color c3, float radius = 0, float feather = 1) {
  float p[4] = {w, h, std::min(radius, std::min(w, h) * 0.5f), feather};
  Vtx v[6] = {{x, y, 0, 0, c0.r, c0.g, c0.b, c0.a}, {x + w, y, 1, 0, c1.r, c1.g, c1.b, c1.a}, {x + w, y + h, 1, 1, c2.r, c2.g, c2.b, c2.a},
              {x, y, 0, 0, c0.r, c0.g, c0.b, c0.a}, {x + w, y + h, 1, 1, c2.r, c2.g, c2.b, c2.a}, {x, y + h, 0, 1, c3.r, c3.g, c3.b, c3.a}};
  push(g, SHAPE, g.white.set, p, v, 6);
}
inline void hgrad(Gfx& g, float x, float y, float w, float h, Color l, Color r, float radius = 0) { rectGrad(g, x, y, w, h, l, r, r, l, radius); }
inline void vgrad(Gfx& g, float x, float y, float w, float h, Color t, Color b, float radius = 0) { rectGrad(g, x, y, w, h, t, t, b, b, radius); }

// Forma em (x, y, w, h); com esfumado > 1 o quad cresce para a opacidade sumir antes da borda dele.
inline void rect(Gfx& g, float x, float y, float w, float h, Color c, float radius = 0, float feather = 1) {
  float m = std::max(feather, 1.f) - 1;
  float p[4] = {w + 2 * m, h + 2 * m, std::min(radius, std::min(w, h) * 0.5f), feather};
  quad(g, SHAPE, g.white.set, p, x - m, y - m, w + 2 * m, h + 2 * m, c);
}
// Traço com pontas redondas e antialias: carimba pontos de diâmetro w ao longo do segmento.
// Todos os pontos têm os mesmos parâmetros, então um ícone inteiro vira um único comando de desenho.
inline void strokeSegment(Gfx& g, float x0, float y0, float x1, float y1, float w, Color c) {
  float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
  int n = std::max(1, int(std::ceil(len / (w * 0.45f))));
  for (int i = 0; i <= n; ++i) { float t = float(i) / n; rect(g, x0 + dx * t - w / 2, y0 + dy * t - w / 2, w, w, c, w / 2); }
}
// Anel ou arco (fração 0..1, horário a partir do topo, pontas redondas) num só quad; cores nos cantos dão o degradê.
inline void arc(Gfx& g, float cx, float cy, float radius, float thick, float span, Color c0, Color c1) {
  if (span <= 0) return;
  float d = 2 * radius + thick + 2, x = cx - d / 2, y = cy - d / 2;
  float p[4] = {d, thick, span, -1};
  Vtx v[6] = {{x, y, 0, 0, c0.r, c0.g, c0.b, c0.a}, {x + d, y, 1, 0, c0.r, c0.g, c0.b, c0.a}, {x + d, y + d, 1, 1, c1.r, c1.g, c1.b, c1.a},
              {x, y, 0, 0, c0.r, c0.g, c0.b, c0.a}, {x + d, y + d, 1, 1, c1.r, c1.g, c1.b, c1.a}, {x, y + d, 0, 1, c1.r, c1.g, c1.b, c1.a}};
  push(g, SHAPE, g.white.set, p, v, 6);
}
// Forma SDF desenhada sem o miolo (hx0,hy0)-(hx1,hy1): para camadas cujo centro fica escondido sob algo opaco
// (véu, sombra e anel por baixo de um painel ou cartão). A borda sai idêntica; a GPU só não pinta os pixels que
// ficariam cobertos (a 1080p cada pixel poupado vale 2,25x). Até 4 faixas do mesmo quad, com o mesmo SDF.
inline void quadHollow(Gfx& g, const float params[4], float x, float y, float w, float h, Color c0, Color c1, Color c2, Color c3,
                       float hx0, float hy0, float hx1, float hy1) {
  if (w <= 0 || h <= 0) return;
  hx0 = std::max(hx0, x); hy0 = std::max(hy0, y); hx1 = std::min(hx1, x + w); hy1 = std::min(hy1, y + h);
  auto mix = [](Color a, Color b, float t) { return Color{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; };
  auto at = [&](float px, float py) { float u = (px - x) / w, v = (py - y) / h; return mix(mix(c0, c1, u), mix(c3, c2, u), v); };
  auto part = [&](float ax, float ay, float bx, float by) {
    if (bx - ax <= 0 || by - ay <= 0) return;
    float u0 = (ax - x) / w, v0 = (ay - y) / h, u1 = (bx - x) / w, v1 = (by - y) / h;
    Color k0 = at(ax, ay), k1 = at(bx, ay), k2 = at(bx, by), k3 = at(ax, by);
    Vtx v[6] = {{ax, ay, u0, v0, k0.r, k0.g, k0.b, k0.a}, {bx, ay, u1, v0, k1.r, k1.g, k1.b, k1.a}, {bx, by, u1, v1, k2.r, k2.g, k2.b, k2.a},
                {ax, ay, u0, v0, k0.r, k0.g, k0.b, k0.a}, {bx, by, u1, v1, k2.r, k2.g, k2.b, k2.a}, {ax, by, u0, v1, k3.r, k3.g, k3.b, k3.a}};
    push(g, SHAPE, g.white.set, params, v, 6);
  };
  if (hx1 - hx0 <= 0 || hy1 - hy0 <= 0) { part(x, y, x + w, y + h); return; }
  part(x, y, x + w, hy0); part(x, hy1, x + w, y + h); part(x, hy0, hx0, hy1); part(hx1, hy0, x + w, hy1);
}
inline void rectHollow(Gfx& g, float x, float y, float w, float h, Color c, float radius, float feather, float hx0, float hy0, float hx1, float hy1) {
  float m = std::max(feather, 1.f) - 1;
  float p[4] = {w + 2 * m, h + 2 * m, std::min(radius, std::min(w, h) * 0.5f), feather};
  quadHollow(g, p, x - m, y - m, w + 2 * m, h + 2 * m, c, c, c, c, hx0, hy0, hx1, hy1);
}
inline void rectGradHollow(Gfx& g, float x, float y, float w, float h, Color c0, Color c1, Color c2, Color c3, float radius, float feather,
                           float hx0, float hy0, float hx1, float hy1) {
  float p[4] = {w, h, std::min(radius, std::min(w, h) * 0.5f), feather};
  quadHollow(g, p, x, y, w, h, c0, c1, c2, c3, hx0, hy0, hx1, hy1);
}
// Sombra suave embaixo de uma forma.
inline void shadow(Gfx& g, float x, float y, float w, float h, float radius, float blur, float alpha) {
  rect(g, x, y, w, h, {0, 0, 0, alpha}, radius, blur);
}
inline void image(Gfx& g, const Tex& t, float x, float y, float w, float h, float radius = 0, Color tint = {1, 1, 1, 1}, float cropX = 1) {
  float p[4] = {w, h, radius, cropX};
  quad(g, IMAGE, t.set, p, x, y, w, h, tint);
}
// Recorte (u0,v0)-(u1,v1) de uma textura, sem cantos arredondados (ícones do atlas).
inline void imagePart(Gfx& g, const Tex& t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color tint) {
  float p[4] = {w, h, 0, 1};
  quad(g, IMAGE, t.set, p, x, y, w, h, tint, u0, v0, u1, v1);
}
// 6.7: recorte de textura com cantos arredondados (vista previa no cartão do Início).
inline void imagePartRound(Gfx& g, const Tex& t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, float radius, Color tint) {
  float p[4] = {w, h, radius, 1};
  quad(g, IMAGE, t.set, p, x, y, w, h, tint, u0, v0, u1, v1);
}
// Um texel da textura esticado num bloco (prévia pixelada): tamanho enorme no parâmetro para o recorte arredondado não cortar.
inline void imageTexel(Gfx& g, const Tex& t, float x, float y, float w, float h, float u, float v, Color tint) {
  float p[4] = {1e6f, 1e6f, 0, 1};
  quad(g, IMAGE, t.set, p, x, y, w, h, tint, u, v, u, v);
}
inline void triangle(Gfx& g, float x0, float y0, float x1, float y1, float x2, float y2, Color c) {
  // shape.frag com raio 0 e tamanho enorme: a distância fica negativa em todo o triângulo (cor cheia)
  float p[4] = {1e6f, 1e6f, 0, 1};
  Vtx v[3] = {{x0, y0, 0.5f, 0.5f, c.r, c.g, c.b, c.a}, {x1, y1, 0.5f, 0.5f, c.r, c.g, c.b, c.a}, {x2, y2, 0.5f, 0.5f, c.r, c.g, c.b, c.a}};
  push(g, SHAPE, g.white.set, p, v, 3);
}

// Texto com o topo da linha em y. Devolve a largura.
inline float text(Gfx& g, int font, const std::string& s, float x, float y, Color c, int align = 0, float track = 0) {
  const Font& f = g.fonts[(size_t)font];
  const auto& line=visualLine(g,s,font);
  if (line.glyphs.empty()) return 0;
  if (line.hasArabic) track=0;
  float w = align ? textWidth(g, font, s, track) : 0;
  float pen = align == 1 ? x - w * 0.5f : align == 2 ? x - w : x;
  float base = std::round(y + f.ascent), start = pen;
  pen = std::round(pen);
  float p[4] = {1, 0, 0, -3};  // w = -3: texto no sombreador unificado
  float anchor=pen; bool shadda=false;
  for (size_t i=0;i<line.glyphs.size();++i) {
    auto cp=line.glyphs[i];
    const Glyph* gl=glyph(f,cp); if (!gl) continue;
    bool mark=textlayout::mark(cp);
    if (!mark) {
      shadda=false;
      for (size_t j=i+1;j<line.glyphs.size() && textlayout::mark(line.glyphs[j]);++j) shadda|=line.glyphs[j]==0x651;
    }
    float gx=mark ? anchor-(gl->x0+gl->x1)*.5f : pen;
    float gy=base-(mark && shadda && cp!=0x651 && cp!=0x650 && cp!=0x64D ? f.size*.18f : 0);
    if (gl->x1>gl->x0) quad(g,TEXT,gl->arabic ? g.arabicAtlas.set : g.atlas.set,p,
      std::round((gx+gl->x0)*g.scaleX)/g.scaleX,std::round((gy+gl->y0)*g.scale)/g.scale,
      gl->x1-gl->x0,gl->y1-gl->y0,c,gl->u0,gl->v0,gl->u1,gl->v1);
    if (!mark) { anchor=pen+gl->adv*.5f; pen+=gl->adv+track; }
  }
  return pen - start - (pen > start ? track : 0);
}

// Linha de texto já "armada": posição e recorte de cada letra no atlas, calculados uma vez. Desenhar depois não
// passa por shaping, cache de texto nem busca de glifos (comentários com muitas linhas por quadro).
struct GlyphRun {
  struct G { float x, y, w, h, u0, v0, u1, v1; };
  std::vector<G> glyphs;
  VkDescriptorSet set = VK_NULL_HANDLE;
  float width = 0;
  bool rtl = false, ok = false;
  uint32_t generation = 0;
};
inline void makeRun(Gfx& g, int font, const std::string& s, GlyphRun& out) {
  out = {}; out.generation = g.fontGeneration;
  const Font& f = g.fonts[(size_t)font];
  const auto& line = visualLine(g, s, font);
  out.rtl = g.rtlText || line.rtl;
  float pen = 0, anchor = 0, base = f.ascent; bool shadda = false;
  for (size_t i = 0; i < line.glyphs.size(); ++i) {
    auto cp = line.glyphs[i];
    const Glyph* gl = glyph(f, cp); if (!gl) continue;
    bool mark = textlayout::mark(cp);
    if (!mark) {
      shadda = false;
      for (size_t j = i + 1; j < line.glyphs.size() && textlayout::mark(line.glyphs[j]); ++j) shadda |= line.glyphs[j] == 0x651;
    }
    float gx = mark ? anchor - (gl->x0 + gl->x1) * .5f : pen;
    float gy = base - (mark && shadda && cp != 0x651 && cp != 0x650 && cp != 0x64D ? f.size * .18f : 0);
    if (gl->x1 > gl->x0) {
      VkDescriptorSet gs = gl->arabic ? g.arabicAtlas.set : g.atlas.set;
      if (out.set && gs != out.set) { out.glyphs.clear(); return; }  // dois atlas na mesma linha: usa o caminho normal
      out.set = gs;
      out.glyphs.push_back({gx + gl->x0, gy + gl->y0, gl->x1 - gl->x0, gl->y1 - gl->y0, gl->u0, gl->v0, gl->u1, gl->v1});
    }
    if (!mark) { anchor = pen + gl->adv * .5f; pen += gl->adv; }
  }
  out.width = pen; out.ok = true;
}
// Desenha a linha pronta; "box" alinha à direita quando o conteúdo é RTL (como textBox).
inline void drawRun(Gfx& g, const GlyphRun& r, float x, float y, float box, Color c) {
  if (!r.ok || r.glyphs.empty()) return;
  float ox = std::round(r.rtl ? x + box - r.width : x), oy = std::round(y);
  float p[4] = {1, 0, 0, -3};
  for (const auto& q : r.glyphs)
    quad(g, TEXT, r.set, p, std::round((ox + q.x) * g.scaleX) / g.scaleX, std::round((oy + q.y) * g.scale) / g.scale, q.w, q.h, c, q.u0, q.v0, q.u1, q.v1);
}
// Caixa de texto: a direção do conteúdo vale também quando a interface está em pt/en/es.
inline float textBox(Gfx& g,int font,const std::string& s,float x,float y,float w,Color c) {
  bool rtl=g.rtlText || visualLine(g,s,font).rtl;
  return text(g,font,s,rtl ? x+w : x,y,c,rtl ? 2 : 0);
}

// Texto com degradê horizontal (cor de cada glifo pela posição).
inline float textGrad(Gfx& g, int font, const std::string& s, float x, float y, Color a, Color b) {
  if (visualLine(g,s,font).glyphs.empty()) return 0;
  if (visualLine(g,s,font).hasArabic) return text(g,font,s,x,y,a);
  const Font& f = g.fonts[(size_t)font];
  float total = std::max(1.f, textWidth(g, font, s)), base = std::round(y + f.ascent), pen = std::round(x);
  float p[4] = {1, 0, 0, -3};  // w = -3: texto no sombreador unificado
  for (auto cp:visualLine(g,s,font).glyphs) {
    const Glyph* gl = glyph(f,cp);
    if (!gl) continue;
    float t0 = (pen + gl->x0 - x) / total, t1 = (pen + gl->x1 - x) / total;
    auto mixc = [&](float t) { t = std::clamp(t, 0.f, 1.f); return Color{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; };
    Color l = mixc(t0), r = mixc(t1);
    float gx = pen + gl->x0, gy = base + gl->y0, gw = gl->x1 - gl->x0, gh = gl->y1 - gl->y0;
    if (gw > 0) {
      Vtx v[6] = {{gx, gy, gl->u0, gl->v0, l.r, l.g, l.b, l.a}, {gx + gw, gy, gl->u1, gl->v0, r.r, r.g, r.b, r.a}, {gx + gw, gy + gh, gl->u1, gl->v1, r.r, r.g, r.b, r.a},
                  {gx, gy, gl->u0, gl->v0, l.r, l.g, l.b, l.a}, {gx + gw, gy + gh, gl->u1, gl->v1, r.r, r.g, r.b, r.a}, {gx, gy + gh, gl->u0, gl->v1, l.r, l.g, l.b, l.a}};
      push(g, TEXT, g.atlas.set, p, v, 6);
    }
    pen += gl->adv;
  }
  return total;
}

inline void videoQuad(Gfx& g, float x, float y, float w, float h, float alpha = 1, bool fill = false) {
  if (!g.video || !g.video->ready) return;
  auto r = display::videoRect(w,h,g.video->w,g.video->h,fill,g.pixelAspect);
  x += r.x; y += r.y; w = r.w; h = r.h;
  bool hd = g.video->bt709, full = g.video->fullRange;
  float c = full ? 1.f : 255.f / 224.f;
  float p[4] = {(hd ? 1.5748f : 1.402f) * c, (hd ? 1.8556f : 1.772f) * c,
                full ? 1.f : 255.f / 219.f, full ? 0.f : 16.f / 255.f};
  // Os dois coeficientes do verde usam a cor constante dos vértices. A matriz já chega pronta ao Xenos.
  // Quatro amostras bilineares só na luma ao reduzir; a crominância 4:2:0 já tem resolução menor que a saída.
  // O afastamento acompanha a razão fonte/saída de cada eixo (display::downscaleTap): 1080p em 720p serrilhava.
  // No modo preencher só a parte visível da fonte (u0..u1, v0..v1) entra na razão.
  float ratioX = g.video->w * (r.u1 - r.u0) / std::max(1.f, w * g.scaleX), ratioY = g.video->h * (r.v1 - r.v0) / std::max(1.f, h * g.scale);
  g.videoFilter[0] = g.video->w > w * g.scaleX + 1 ? display::downscaleTap(ratioX) / g.video->w : 0;
  g.videoFilter[1] = g.video->h > h * g.scale + 1 ? display::downscaleTap(ratioY) / g.video->h : 0;
  quad(g, VIDEO, g.video->set, p, x, y, w, h, {(hd ? .187324f : .344136f) * c, (hd ? .468124f : .714136f) * c, 0, alpha},r.u0,r.v0,r.u1,r.v1);
}

// ---------------------------------------------------------------- vídeo
// A ilha cabe no quadro de vídeo em 16:9. Em letterbox que corta a ilha, usa a transparência sobre a faixa preta.
inline void playerIsland(Gfx& g, float x, float w) {
  constexpr float y = 640, h = 52;
  Video* v = g.video;
  if (v && v->ready && !g.insetX && g.extent.width*9 == g.extent.height*16) {
    float scale = std::min(1280.f / v->w, 720.f / v->h);
    float vw = scale * v->w, vh = scale * v->h;
    float left = (1280 - vw) / 2, top = (720 - vh) / 2;
    if (x >= left && x + w <= left + vw && y + h <= top + vh) {
      float p[4] = {w, h, v->fullRange ? 1.f : 0.f, v->bt709 ? 1.f : 0.f};
      auto corner = [&](float u, float t) -> Vtx {
        float px = x + u * w, py = y + t * h;
        return {px, py, u, t, (px - left) / vw, (py - top) / vh, 6.f / vw, 6.f / vh};
      };
      Vtx vertices[] = {corner(0,0), corner(1,0), corner(1,1), corner(0,0), corner(1,1), corner(0,1)};
      push(g, ISLAND, v->set, p, vertices, 6);
      return;
    }
  }
  rect(g, x, y, w, h, {0,0,0,160.f/255}, h / 2);
}

// Onde Cb e Cr começam no staging. O V4X só copia buffer para imagem em offsets múltiplos de 4 e o YUV chega colado: numa fonte 854x468
// o Cr cairia no byte 499590 e o vkEndCommandBuffer falharia no primeiro quadro (caminho safe).
struct VideoPlanes { size_t cb, cr, bytes; };
inline VideoPlanes videoPlanes(int w, int h) {
  size_t y = (size_t)w * h, c = (size_t)((w + 1) / 2) * ((h + 1) / 2);
  size_t cb = (y + 3) & ~size_t(3), cr = (cb + c + 3) & ~size_t(3);
  return {cb, cr, cr + c};
}
// Y, Cb e Cr colados (como o decodificador entrega) para os offsets alinhados do staging; false se `size` não é um quadro w x h inteiro.
inline bool videoCopyPlanes(uint8_t* to, const uint8_t* from, size_t size, int w, int h) {
  VideoPlanes planes = videoPlanes(w, h); size_t ySize = (size_t)w * h, cSize = planes.bytes - planes.cr;
  if (size != ySize + 2 * cSize) return false;
  std::memcpy(to, from, ySize); std::memcpy(to + planes.cb, from + ySize, cSize); std::memcpy(to + planes.cr, from + ySize + cSize, cSize);
  return true;
}
inline void videoCreate(Gfx& g, Video& v, int w, int h) {
  v.w = w; v.h = h;
  v.y = makeImage(g, w, h, VK_FORMAT_R8_UNORM, false);
  v.cb = makeImage(g, (w + 1) / 2, (h + 1) / 2, VK_FORMAT_R8_UNORM, false);
  v.cr = makeImage(g, (w + 1) / 2, (h + 1) / 2, VK_FORMAT_R8_UNORM, false);
  v.set = allocSet(g, g.vidLayout);
  bindImage(g, v.set, 0, v.y.view); bindImage(g, v.set, 1, v.cb.view); bindImage(g, v.set, 2, v.cr.view);
  size_t bytes = videoPlanes(w, h).bytes;
  for (auto& s : v.staging) { s = makeBuf(g, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true); std::memset(s.map, 0, bytes); }
  v.ready = false;
}
inline void videoDestroy(Gfx& g, Video& v) {
  vkDeviceWaitIdle(g.dev);
  for (auto& held : g.retained) held.reset();
  if (!v.surface) {
    for (Tex* t : {&v.y, &v.cb, &v.cr}) { if (t->img) { vkDestroyImageView(g.dev, t->view, nullptr); vkDestroyImage(g.dev, t->img, nullptr); vkFreeMemory(g.dev, t->mem, nullptr); } }
    if (v.set) vkFreeDescriptorSets(g.dev, g.pool, 1, &v.set);
  }
  v.y = {}; v.cb = {}; v.cr = {}; v.surface.reset();
  v.set = VK_NULL_HANDLE;
  for (auto& s : v.staging) freeBuf(g, s);
  v.ready = false; v.pending[0] = v.pending[1] = false;
}
// Ponteiro para o staging do quadro da vez: o app escreve Y, Cb e Cr colados e chama videoCommit.
inline uint8_t* videoStaging(Gfx& g, Video& v) { return (uint8_t*)v.staging[g.fi].map; }
inline void videoCommit(Gfx& g, Video& v) { v.pending[g.fi] = true; v.ready = true; }
inline void videoUpload(Gfx& g, Video& v, const void* bytes, size_t size, double pts) {
  uint64_t began = SDL_GetTicksNS();
  if (!videoCopyPlanes(videoStaging(g,v), static_cast<const uint8_t*>(bytes), size, v.w, v.h)) std::memcpy(videoStaging(g,v), bytes, size);
  v.copiedNs = SDL_GetTicksNS() - began; v.pts = pts;
  ++g.uploadCount; g.uploadBytes += size; g.uploadNs += v.copiedNs; g.uploadMaxNs = std::max(g.uploadMaxNs,v.copiedNs);
  uint64_t now = SDL_GetTicks();
  if (!g.uploadAt) g.uploadAt = now;
  if (g.videoMetrics) LOG("upload-quadro: pts %.6f, %dx%d, %u bytes, staging %.3f ms",pts,v.w,v.h,(unsigned)size,v.copiedNs / 1e6);
  videoCommit(g,v);
}

// ---------------------------------------------------------------- setup e quadro
inline void makeSwapchain(Gfx& g, int w, int h) {
  boot_event("begin","gpu.swapchain","surface=%dx%d",w,h);
  VkSurfaceCapabilitiesKHR caps; VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, g.surface, &caps));
  g.extent = caps.currentExtent.width != UINT32_MAX ? caps.currentExtent : VkExtent2D{(uint32_t)w, (uint32_t)h};
  g.scaleX = g.scale = g.extent.height / 720.f;
  uint32_t n = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &n, nullptr);
  std::vector<VkSurfaceFormatKHR> fmts(n); vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &n, fmts.data());
  g.format = fmts[0].format; for (auto& f : fmts) if (f.format == VK_FORMAT_B8G8R8A8_UNORM) g.format = f.format;
  VkSwapchainCreateInfoKHR si{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  si.surface = g.surface; si.minImageCount = std::max(2u, caps.minImageCount); si.imageFormat = g.format;
  si.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR; si.imageExtent = g.extent; si.imageArrayLayers = 1;
  si.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (g.readback ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
  si.preTransform = caps.currentTransform; si.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; si.presentMode = VK_PRESENT_MODE_FIFO_KHR; si.clipped = VK_TRUE;
#ifdef __XSDK__
  // O kernel pode mudar o viewport entre a escolha da saída e a abertura do display: o V4X então fecha o display,
  // reescolhe a saída e devolve OUT_OF_DATE; superfície e extensão são refeitas uma vez em vez de falhar a partida.
  VkResult created = vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap);
  if (created == VK_ERROR_OUT_OF_DATE_KHR) {
    boot_event("begin","gpu.swapchain-retry","display opened at another extent than the chosen %ux%u",g.extent.width,g.extent.height);
    vkDestroySurfaceKHR(g.inst, g.surface, nullptr); g.surface = displaySurface(g);
    VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, g.surface, &caps));
    g.extent = caps.currentExtent; g.scaleX = g.scale = g.extent.height / 720.f;
    si.surface = g.surface; si.imageExtent = g.extent;
    boot_event("end","gpu.swapchain-retry","extent=%ux%u",g.extent.width,g.extent.height);
    created = vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap);
  }
  if (created != VK_SUCCESS) VK_FAIL(created, "vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap)");
#else
  VK(vkCreateSwapchainKHR(g.dev, &si, nullptr, &g.swap));
#endif
  vkGetSwapchainImagesKHR(g.dev, g.swap, &n, nullptr); g.images.resize(n); vkGetSwapchainImagesKHR(g.dev, g.swap, &n, g.images.data());
  VkAttachmentDescription at{}; at.format = g.format; at.samples = VK_SAMPLE_COUNT_1_BIT; at.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; at.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  at.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; at.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; at.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  VkAttachmentReference cr{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
  VkSubpassDescription sp{}; sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &cr;
  VkSubpassDependency dep{}; dep.srcSubpass = VK_SUBPASS_EXTERNAL; dep.dstSubpass = 0;
  dep.srcStageMask = dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO}; rp.attachmentCount = 1; rp.pAttachments = &at; rp.subpassCount = 1; rp.pSubpasses = &sp; rp.dependencyCount = 1; rp.pDependencies = &dep;
  VK(vkCreateRenderPass(g.dev, &rp, nullptr, &g.pass));
  g.views.resize(n); g.fbs.resize(n);
  for (uint32_t i = 0; i < n; i++) {
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = g.images[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = g.format; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK(vkCreateImageView(g.dev, &vi, nullptr, &g.views[i]));
    VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO}; fi.renderPass = g.pass; fi.attachmentCount = 1; fi.pAttachments = &g.views[i];
    fi.width = g.extent.width; fi.height = g.extent.height; fi.layers = 1;
    VK(vkCreateFramebuffer(g.dev, &fi, nullptr, &g.fbs[i]));
  }
}

inline float outputAspect();
inline void updatePixelAspect(Gfx& g) {
  float aspect = outputAspect();
  g.pixelAspect = aspect > 0 && g.extent.height ? aspect * g.extent.height / g.extent.width : 1.f;
  if (std::fabs(g.pixelAspect - 1.f) > .01f) LOG("saida: pixel %.3f:1 (aspecto fisico %.3f, framebuffer %ux%u)",g.pixelAspect,aspect,g.extent.width,g.extent.height);
}
inline bool init(Gfx& g, int W, int H, const char* title) {
  tube360_video_policy_init();
  g.simFrameDelay=tube360_board_sim_frame_delay();
#ifndef __XSDK__
  if(tube360_board_sim_step(TUBE360_SIM_DISPLAY) || tube360_board_sim_extent(H,tube360_native_video(),&W,&H)<0) {
    SDL_SetError("board-sim: display-open rejected (injected failure or safe interlaced viewport)");
    return false;
  }
#endif
#ifdef __XSDK__
  int requested=H; H=tube360_set_output(H); W=H*16/9;
  LOG("saida: solicitada %dp, altura selecionada %d; framebuffer real na extensao display",requested,H);
#endif
  boot_event("begin","gpu.instance","Vulkan instance and surface");
  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO}; app.pApplicationName = title; app.apiVersion = VK_API_VERSION_1_0;
  VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &app;
#ifdef __XSDK__
  const char* instExt[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME};
  ici.enabledExtensionCount = 2; ici.ppEnabledExtensionNames = instExt;
  VK(vkCreateInstance(&ici, nullptr, &g.inst));
#else
  g.win = SDL_CreateWindow(title, W, H, SDL_WINDOW_VULKAN);
  if (!g.win) { LOG("janela: %s", SDL_GetError()); return false; }
  Uint32 extN = 0; const char* const* instExt = SDL_Vulkan_GetInstanceExtensions(&extN);
  ici.enabledExtensionCount = extN; ici.ppEnabledExtensionNames = instExt;
  VK(vkCreateInstance(&ici, nullptr, &g.inst));
  if (!SDL_Vulkan_CreateSurface(g.win, g.inst, nullptr, &g.surface)) { LOG("superfície: %s", SDL_GetError()); return false; }
#endif
  boot_event("end","gpu.instance","ready");
  boot_event("begin","gpu.device","physical GPU and queue");
  uint32_t n = 0; vkEnumeratePhysicalDevices(g.inst, &n, nullptr);
  if(!n)fail("No Vulkan GPU");
  std::vector<VkPhysicalDevice> devs(n); vkEnumeratePhysicalDevices(g.inst, &n, devs.data()); g.phys = devs[0];
#ifdef __XSDK__
  g.surface = displaySurface(g);
#endif
  vkGetPhysicalDeviceMemoryProperties(g.phys, &g.memProps);
  vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &n, nullptr);
  std::vector<VkQueueFamilyProperties> fams(n); vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &n, fams.data());
  for (uint32_t i = 0; i < n; i++) { VkBool32 pres = 0; vkGetPhysicalDeviceSurfaceSupportKHR(g.phys, i, g.surface, &pres); if ((fams[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && pres) { g.family = i; break; } }
  float prio = 1; VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qi.queueFamilyIndex = g.family; qi.queueCount = 1; qi.pQueuePriorities = &prio;
  const char* devExt[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qi; dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = devExt;
  VK(vkCreateDevice(g.phys, &dci, nullptr, &g.dev)); vkGetDeviceQueue(g.dev, g.family, 0, &g.queue);
  boot_event("end","gpu.device","ready queue_family=%u",g.family);
  if (fams[g.family].timestampValidBits) {
    VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(g.phys,&props);
    g.timestampNs = props.limits.timestampPeriod;
    unsigned bits = fams[g.family].timestampValidBits;
    g.timestampMask = bits >= 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
    VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; q.queryType = VK_QUERY_TYPE_TIMESTAMP; q.queryCount = 4;
    if (vkCreateQueryPool(g.dev,&q,nullptr,&g.frameQueries) != VK_SUCCESS) g.frameQueries = VK_NULL_HANDLE;
  }
  if (g.videoMetrics >= 2 && fams[g.family].timestampValidBits) {
    VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(g.phys,&props);
    g.timestampNs = props.limits.timestampPeriod;
    unsigned bits = fams[g.family].timestampValidBits;
    g.timestampMask = bits >= 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
    VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO}; q.queryType = VK_QUERY_TYPE_TIMESTAMP; q.queryCount = 6;
    if (vkCreateQueryPool(g.dev,&q,nullptr,&g.videoQueries) != VK_SUCCESS) g.videoQueries = VK_NULL_HANDLE;
    LOG("sonda GPU: %s, periodo %.3f ns; comparar com sonda desligada",g.videoQueries ? "ativa" : "indisponivel",g.timestampNs);
  }
  makeSwapchain(g, W, H);
  updatePixelAspect(g);
  boot_event("end","gpu.swapchain","extent=%ux%u buffers=%u",g.extent.width,g.extent.height,unsigned(g.images.size()));
  boot_event("begin","gpu.resources","descriptors, command buffers and pipelines");
  LOG("tela %ux%u", g.extent.width, g.extent.height);
  VkDescriptorSetLayoutBinding tb{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
  VkDescriptorSetLayoutCreateInfo tl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; tl.bindingCount = 1; tl.pBindings = &tb;
  VK(vkCreateDescriptorSetLayout(g.dev, &tl, nullptr, &g.texLayout));
  VkDescriptorSetLayoutBinding vb[3] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}, {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}, {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
  VkDescriptorSetLayoutCreateInfo vl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; vl.bindingCount = 3; vl.pBindings = vb;
  VK(vkCreateDescriptorSetLayout(g.dev, &vl, nullptr, &g.vidLayout));
  VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32};
  VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pl.setLayoutCount = 1; pl.pSetLayouts = &g.texLayout; pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pcr;
  VK(vkCreatePipelineLayout(g.dev, &pl, nullptr, &g.texPL));
  pcr.size = 48; pl.pSetLayouts = &g.vidLayout; VK(vkCreatePipelineLayout(g.dev, &pl, nullptr, &g.vidPL));
  VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 600};
  VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO}; dp.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; dp.maxSets = 300; dp.poolSizeCount = 1; dp.pPoolSizes = &ps;
  VK(vkCreateDescriptorPool(g.dev, &dp, nullptr, &g.pool));
  VkSamplerCreateInfo smp{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; smp.magFilter = smp.minFilter = VK_FILTER_LINEAR; smp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
  smp.addressModeU = smp.addressModeV = smp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; smp.maxLod = 0;
  VK(vkCreateSampler(g.dev, &smp, nullptr, &g.sampler));
  VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cp.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; cp.queueFamilyIndex = g.family;
  VK(vkCreateCommandPool(g.dev, &cp, nullptr, &g.cmdPool));
  VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ca.commandPool = g.cmdPool; ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ca.commandBufferCount = 2;
  VK(vkAllocateCommandBuffers(g.dev, &ca, g.cbs));
  for (int i = 0; i < 2; i++) {
    VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; fc.flags = VK_FENCE_CREATE_SIGNALED_BIT; VK(vkCreateFence(g.dev, &fc, nullptr, &g.fences[i]));
    VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VK(vkCreateSemaphore(g.dev, &sc, nullptr, &g.acqs[i])); VK(vkCreateSemaphore(g.dev, &sc, nullptr, &g.rends[i]));
    g.vbuf[i] = makeBuf(g, (VkDeviceSize)g.vcap * sizeof(Vtx), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  }
  for (int p = 0; p < PIPE_COUNT; p++) g.pipes[p] = makePipeline(g, (Pipe)p);
  boot_event("end","gpu.resources","ready");
  boot_event("begin","gpu.white-texture","initial upload and GPU wait");
  g.white = makeImage(g, 4, 4, VK_FORMAT_R8G8B8A8_UNORM, true);
  std::vector<uint8_t> w(64, 255); upload(g, g.white, w.data(), w.size());
  boot_event("end","gpu.white-texture","ready");
  return true;
}

inline float outputAspect() {
#ifdef __XSDK__
  return tube360_output_aspect();
#else
  // Só na bancada desktop: XT_TEST_ASPECT=1.333 monta a interface como numa TV 4:3 (largura lógica 960) na janela de PC.
  static const float testAspect = std::getenv("XT_TEST_ASPECT") ? float(std::atof(std::getenv("XT_TEST_ASPECT"))) : 0.f;
  return testAspect > 0 ? testAspect : tube360_board_sim_aspect();
#endif
}
inline bool fixedOutput() {
#ifdef __XSDK__
  return tube360_output_fixed();
#else
  // Só na bancada desktop: exercita o mesmo veto de saída sem simular uma placa real.
  static bool fixed=std::getenv("XT_TEST_FIXED_OUTPUT") && !std::strcmp(std::getenv("XT_TEST_FIXED_OUTPUT"),"1");
  return fixed || (tube360_board_sim_active() && (!tube360_native_video() || tube360_board_sim_sd()));
#endif
}
inline bool output(Gfx& g, int height) {
  g.outputRejected=false;
  boot_event("begin","settings.output","requested=%d current=%ux%u fixed=%d",height,g.extent.width,g.extent.height,fixedOutput());
  if(tube360_board_sim_step(TUBE360_SIM_OUTPUT)){g.outputRejected=true;boot_event("error","settings.output","injected failure before GPU teardown");return false;}
  if(fixedOutput()) {
    LOG("saida: modo fixo mantém %ux%u; pedido %dp salvo",g.extent.width,g.extent.height,height);
    boot_event("end","settings.output","requested=%d actual=%ux%u fixed: display, framebuffer, pipelines and atlas unchanged",height,g.extent.width,g.extent.height);return false;
  }
#ifndef __XSDK__
  int width=height==480?640:height*16/9;
  if(tube360_board_sim_extent(height,tube360_native_video(),&width,&height)<0)return false;
#endif
  quiesce(g,"output change");
  boot_event("begin","settings.output-retire","pipelines, framebuffers and swapchain; GPU stopped");
  for (VkPipeline& p : g.pipes) vkDestroyPipeline(g.dev,p,nullptr);
  for (auto fb : g.fbs) vkDestroyFramebuffer(g.dev,fb,nullptr);
  for (auto view : g.views) vkDestroyImageView(g.dev,view,nullptr);
  vkDestroyRenderPass(g.dev,g.pass,nullptr); vkDestroySwapchainKHR(g.dev,g.swap,nullptr);
  boot_event("end","settings.output-retire","retired");
#ifdef __XSDK__
  height=tube360_set_output(height);
  vkDestroySurfaceKHR(g.inst,g.surface,nullptr); g.surface=displaySurface(g);
#else
  SDL_SetWindowSize(g.win,width,height);
#endif
  makeSwapchain(g,
#ifdef __XSDK__
    height==480 ? 640 : height*16/9,
#else
    width,
#endif
    height);
  updatePixelAspect(g);
  for (int p=0;p<PIPE_COUNT;++p) g.pipes[p]=makePipeline(g,(Pipe)p);
  for (auto& sample : g.samples) sample.pending=false;
  g.bootFrame=true;
  boot_event("begin","app.first-frame","recreated output: verify new first submission");
  LOG("saida: framebuffer %ux%u, escala UI %.2f",g.extent.width,g.extent.height,g.scale);
  boot_event("end","settings.output","requested=%d actual=%ux%u",height,g.extent.width,g.extent.height);
  return true;
}

// 8.0.3: com o Guide recém-aberto, cada etapa do quadro vai ao boot-app.log (gravado na hora). Se o console travar aí, a última
// linha diz onde; fora disso não escreve nada.
// 8.0.4: as mesmas linhas vão também ao tube360.log: depois de uma queda quem monta o informe é o default.xex, que a atualização
// pelo console não troca, e o de versões antigas só envia esse registro.
inline int systemTrace = 0;
inline void traceStage(const char* stage) { if (systemTrace > 0) { boot_event("info", "trace.guide", "left=%d %s", systemTrace, stage); LOG("guide: trace left=%d %s", systemTrace, stage); } }
inline void begin(Gfx& g) {
  if(g.simFrameDelay)SDL_Delay(g.simFrameDelay);
  uint64_t began = SDL_GetTicksNS();
  if(g.bootFrame)boot_event("begin","frame.fence","first-frame timeout=5000ms");
  VK(vkWaitForFences(g.dev, 1, &g.fences[g.fi], VK_TRUE, g.bootFrame?5000000000ULL:UINT64_MAX));
  if(g.bootFrame)boot_event("end","frame.fence","ready");
  g.fenceNs = SDL_GetTicksNS() - began;
  traceStage("fence ready");
  g.retained[g.fi].reset();
  if (g.framePending[g.fi]) {
    uint64_t stamps[2]{};
    if (vkGetQueryPoolResults(g.dev,g.frameQueries,g.fi * 2,2,sizeof(stamps),stamps,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
      g.gpuFrameMs = ((stamps[1]-stamps[0]) & g.timestampMask) * g.timestampNs / 1e6;
    g.framePending[g.fi] = false;
  }
  auto& sample = g.samples[g.fi];
  if (sample.pending) {
    uint64_t stamps[3]{};
    if (vkGetQueryPoolResults(g.dev,g.videoQueries,g.fi * 3,3,sizeof(stamps),stamps,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
      LOG("gpu-quadro: pts %.6f, %dx%d, upload %.3f ms, desenho %.3f ms, total %.3f ms, espera-fence %.3f ms",sample.pts,sample.w,sample.h,
          ((stamps[1]-stamps[0]) & g.timestampMask) * g.timestampNs / 1e6,((stamps[2]-stamps[1]) & g.timestampMask) * g.timestampNs / 1e6,
          ((stamps[2]-stamps[0]) & g.timestampMask) * g.timestampNs / 1e6,(SDL_GetTicksNS()-began) / 1e6);
    sample.pending = false;
  }
  g.frameVerts = (uint32_t)g.verts.size(); g.frameCmds = (uint32_t)g.cmds.size();
  g.verts.clear(); g.cmds.clear();
}

// Grava e apresenta. Se shotPath, copia a imagem para um PPM (só no PC, para conferir a interface).
inline void end(Gfx& g, const char* shotPath = nullptr) {
  uint64_t acquireAt = SDL_GetTicksNS();
  if(g.bootFrame)boot_event("begin","frame.acquire","first-frame timeout=5000ms");
  VkResult acquired = vkAcquireNextImageKHR(g.dev, g.swap, g.bootFrame?5000000000ULL:UINT64_MAX, g.acqs[g.fi], VK_NULL_HANDLE, &g.img);
#ifndef __XSDK__
  // Só no PC uma janela pode ser minimizada ou mudar de tamanho: pula o quadro em vez de abortar.
  if (acquired == VK_ERROR_OUT_OF_DATE_KHR && !g.bootFrame) { g.outOfDate = true; SDL_Delay(16); return; }
  // SUBOPTIMAL é sucesso: a imagem serve mesmo com a janela levemente diferente (p. ex. 1280x718).
  // Não recria: o WSLg pode repetir o mesmo tamanho e isso viraria um ciclo de recriação.
  if (acquired == VK_SUBOPTIMAL_KHR) acquired = VK_SUCCESS;
#endif
  VK(acquired);
  if(g.bootFrame)boot_event("end","frame.acquire","image=%u",g.img);
  g.acquireNs = SDL_GetTicksNS() - acquireAt;
  traceStage("image acquired");
  uint64_t recordAt = SDL_GetTicksNS();
  VK(vkResetFences(g.dev, 1, &g.fences[g.fi]));
  VkCommandBuffer c = g.cbs[g.fi];
  VK(vkResetCommandBuffer(c, 0));
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; VK(vkBeginCommandBuffer(c, &bi));
  bool uploaded = g.video && g.video->pending[g.fi];
  bool measure = g.videoQueries && uploaded;
  bool frameMeasure = g.monitor && g.frameQueries;
  if (frameMeasure) {
    vkCmdResetQueryPool(c,g.frameQueries,g.fi * 2,2);
    vkCmdWriteTimestamp(c,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,g.frameQueries,g.fi * 2);
  }
  uint32_t query = g.fi * 3;
  if (measure) {
    vkCmdResetQueryPool(c,g.videoQueries,query,3);
    vkCmdWriteTimestamp(c,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,g.videoQueries,query);
    g.samples[g.fi] = {true,g.video->pts,g.video->copiedNs / 1e6,g.video->w,g.video->h};
  }
  if (g.video && g.video->pending[g.fi]) {
    Video& v = *g.video; v.pending[g.fi] = false;
    if (v.surface) {
      for (Tex* t : {&v.y, &v.cb, &v.cr})
        barrier(c,t->img,v.surface->submitted ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_PREINITIALIZED,
                VK_IMAGE_LAYOUT_GENERAL,VK_ACCESS_HOST_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
      v.surface->submitted = true;
    } else {
    VideoPlanes planes = videoPlanes(v.w, v.h);
    VkDeviceSize off = 0;
    for (Tex* t : {&v.y, &v.cb, &v.cr}) {
      off = t == &v.y ? 0 : t == &v.cb ? planes.cb : planes.cr;
      barrier(c, t->img, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
      VkBufferImageCopy r{}; r.bufferOffset = off; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {(uint32_t)t->w, (uint32_t)t->h, 1};
      vkCmdCopyBufferToImage(c, v.staging[g.fi].b, t->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r);
      barrier(c, t->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
    }
  }
  if (measure) vkCmdWriteTimestamp(c,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,g.videoQueries,query+1);
  if (!g.verts.empty()) std::memcpy(g.vbuf[g.fi].map, g.verts.data(), g.verts.size() * sizeof(Vtx));
  VkClearValue clear{}; clear.color = {{g.clearColor.r, g.clearColor.g, g.clearColor.b, 1}};
  VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO}; rb.renderPass = g.pass; rb.framebuffer = g.fbs[g.img]; rb.renderArea = {{0, 0}, g.extent}; rb.clearValueCount = 1; rb.pClearValues = &clear;
  vkCmdBeginRenderPass(c, &rb, VK_SUBPASS_CONTENTS_INLINE);
  VkRect2D sc{{0, 0}, g.extent}; vkCmdSetScissor(c, 0, 1, &sc);
  VkDeviceSize zero = 0; vkCmdBindVertexBuffers(c, 0, 1, &g.vbuf[g.fi].b, &zero);
  float screen[4] = {2.f / g.extent.width, 2.f / g.extent.height, -1, -1};
  int bound = -1; VkDescriptorSet boundSet = VK_NULL_HANDLE;
  for (auto& cmd : g.cmds) {
    VkPipelineLayout layout = (cmd.pipe == VIDEO || cmd.pipe == ISLAND) ? g.vidPL : g.texPL;
    if ((int)cmd.pipe != bound) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipes[cmd.pipe]); bound = (int)cmd.pipe; boundSet = VK_NULL_HANDLE; }
    if (cmd.set != boundSet) { vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &cmd.set, 0, nullptr); boundSet = cmd.set; }
    float pc[12] = {screen[0], screen[1], screen[2], screen[3], cmd.params[0], cmd.params[1], cmd.params[2], cmd.params[3],g.videoFilter[0],g.videoFilter[1],0,0};
    vkCmdPushConstants(c, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, cmd.pipe == VIDEO ? 48 : 32, pc);
    vkCmdDraw(c, cmd.count, 1, cmd.first, 0);
  }
  vkCmdEndRenderPass(c);
  if (measure) vkCmdWriteTimestamp(c,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,g.videoQueries,query+2);
  if (frameMeasure) { vkCmdWriteTimestamp(c,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,g.frameQueries,g.fi * 2 + 1); g.framePending[g.fi] = true; }
  Buf shot;
  if (shotPath && g.readback) {
    shot = makeBuf(g, (VkDeviceSize)g.extent.width * g.extent.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    barrier(c, g.images[g.img], VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy r{}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {g.extent.width, g.extent.height, 1};
    vkCmdCopyImageToBuffer(c, g.images[g.img], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot.b, 1, &r);
    barrier(c, g.images[g.img], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
  }
  VK(vkEndCommandBuffer(c));
  g.recordNs = SDL_GetTicksNS() - recordAt;
  if (g.video && g.video->surface) g.retained[g.fi] = g.video->surface;
  VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.waitSemaphoreCount = 1; si.pWaitSemaphores = &g.acqs[g.fi]; si.pWaitDstStageMask = &waitStage;
  si.commandBufferCount = 1; si.pCommandBuffers = &c; si.signalSemaphoreCount = 1; si.pSignalSemaphores = &g.rends[g.fi];
  uint64_t beganSubmit = SDL_GetTicksNS();
  if(g.bootFrame)boot_event("begin","frame.submit","dark clear then UI");
  VK(vkQueueSubmit(g.queue, 1, &si, g.fences[g.fi]));
  if(g.bootFrame)boot_event("end","frame.submit","submitted");
  traceStage("frame submitted");
  uint64_t submission = SDL_GetTicksNS() - beganSubmit, beganPresent = SDL_GetTicksNS();
  VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &g.rends[g.fi]; pi.swapchainCount = 1; pi.pSwapchains = &g.swap; pi.pImageIndices = &g.img;
  if(g.bootFrame)boot_event("begin","frame.present","waiting for present return");
  VkResult presented=vkQueuePresentKHR(g.queue, &pi);
  traceStage("present returned");
  if (systemTrace > 0) --systemTrace;
#ifndef __XSDK__
  if (presented == VK_ERROR_OUT_OF_DATE_KHR && !g.bootFrame) g.outOfDate = true;
  if (presented == VK_SUBOPTIMAL_KHR) presented = VK_SUCCESS;
#endif
  if(g.bootFrame) {
    boot_event(presented==VK_SUCCESS?"end":"error","frame.present","result=%d",int(presented));
    VK(presented);
    boot_event("begin","frame.complete","GPU fence timeout=5000ms; physical screen cannot be verified by software");
    VK(vkWaitForFences(g.dev,1,&g.fences[g.fi],VK_TRUE,5000000000ULL));
    boot_event("end","frame.complete","GPU finished first submission");
    boot_event("end","app.first-frame","rendered and present returned");
    g.bootFrame=false;
  }
  if (uploaded) {
    uint64_t presentation = SDL_GetTicksNS() - beganPresent, now = SDL_GetTicks();
    g.submitNs += submission; g.presentNs += presentation;
    if (g.videoMetrics) LOG("render-quadro: pts %.6f, submit-CPU %.3f ms, present-CPU %.3f ms, monotonic-ms %.3f",g.video->pts,submission / 1e6,presentation / 1e6,SDL_GetTicksNS()/1e6);
    if (now - g.uploadAt >= 1000 && g.uploadCount) {
      LOG("upload: %dx%d, %llu quadros, %.2f MB/s, staging %.3f ms/quadro, max %.3f ms, submit-CPU %.3f ms, present-CPU %.3f ms, GPU %s",
          g.video->w,g.video->h,(unsigned long long)g.uploadCount,g.uploadBytes / 1000.0 / (now - g.uploadAt),
          g.uploadNs / 1e6 / g.uploadCount,g.uploadMaxNs / 1e6,g.submitNs / 1e6 / g.uploadCount,g.presentNs / 1e6 / g.uploadCount,
          g.videoQueries ? "timestamps ligados" : "sem sonda");
      LOG("pipeline: direto %llu/%llu, ultimo fence %.3f ms, acquire %.3f ms, gravacao %.3f ms; 1 submit/quadro",
          (unsigned long long)g.directCount,(unsigned long long)g.uploadCount,g.fenceNs/1e6,g.acquireNs/1e6,g.recordNs/1e6);
      g.uploadAt = now; g.uploadCount = g.uploadBytes = g.uploadNs = g.uploadMaxNs = g.submitNs = g.presentNs = 0;
      g.directCount = 0;
    }
  }
  if (shot.b) {
    VK(vkWaitForFences(g.dev, 1, &g.fences[g.fi], VK_TRUE, UINT64_MAX));
    if (FILE* f = std::fopen(shotPath, "wb")) {
      std::fprintf(f, "P6\n%u %u\n255\n", g.extent.width, g.extent.height);
      const uint8_t* p = (const uint8_t*)shot.map;
      bool bgr = g.format == VK_FORMAT_B8G8R8A8_UNORM;
      // Converte num buffer e grava de uma vez.
      size_t n = (size_t)g.extent.width * g.extent.height;
      // A memória mapeada é lenta para ler byte a byte: copia em bloco antes de converter (~275 ms → ~25 ms por captura).
      std::vector<uint8_t> raw(n * 4); std::memcpy(raw.data(), p, raw.size()); p = raw.data();
      std::vector<uint8_t> rgb(n * 3);
      for (size_t i = 0; i < n; i++) { rgb[i * 3] = p[i * 4 + (bgr ? 2 : 0)]; rgb[i * 3 + 1] = p[i * 4 + 1]; rgb[i * 3 + 2] = p[i * 4 + (bgr ? 0 : 2)]; }
      std::fwrite(rgb.data(), 1, rgb.size(), f);
      std::fclose(f);
    }
    freeBuf(g, shot);
  }
  g.fi ^= 1;
}

}  // namespace gfx
