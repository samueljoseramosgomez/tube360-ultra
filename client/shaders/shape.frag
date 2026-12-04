#version 450
// Retângulo arredondado por distância assinada (subconjunto do xost: sem if nem bit). Só retângulo, sem texto nem
// anel: é o caminho barato para formas GRANDES (fundos, brilhos, véus de tela cheia), onde o custo por pixel do
// sombreador unificado (text.frag calcula texto, retângulo e anel em todo pixel) pesaria na GPU.
// vParams: x, y = tamanho do quad em px; z = raio; w = esfumado em px (> 1: o quad vem f - 1 px maior de cada lado).
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) in vec4 vParams;
layout(location = 0) out vec4 outColor;
void main() {
  vec2 size = vParams.xy;
  float r = vParams.z;
  float feather = max(vParams.w, 1.0);
  vec2 halfShape = size * 0.5 - vec2(feather - 1.0);
  vec2 p = (vUv - vec2(0.5)) * size;
  vec2 q = abs(p) - (halfShape - vec2(r));
  float d = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
  float inside = clamp(0.5 - d / feather, 0.0, 1.0);
  outColor = vec4(vColor.rgb, vColor.a * inside);
}
