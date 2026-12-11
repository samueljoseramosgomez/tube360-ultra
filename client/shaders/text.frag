#version 450
// Interface unificada: texto, retângulos arredondados e anéis no mesmo desenho (subconjunto do xost: sem if nem bit).
// Texto quando vParams.w <= -2.5: atlas de um canal (cobertura) vezes a cor; x = escala, y = deslocamento do contraste.
// Anel quando -2.5 < w <= -0.5 e retângulo nos demais casos: mesmas fórmulas de shape.frag.
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) in vec4 vParams;  // parâmetros por vértice (ver ui.vert)
layout(location = 0) out vec4 outColor;

float atan2Fast(float y, float x) {
  float ax = abs(x), ay = abs(y);
  float a = min(ax, ay) / max(max(ax, ay), 0.00001);
  float s = a * a;
  float r = ((-0.0464964749 * s + 0.15931422) * s - 0.327622764) * s * a + a;
  r = mix(r, 1.57079637 - r, step(ax, ay));
  r = mix(r, 3.14159274 - r, step(x, 0.0));
  return mix(r, -r, step(y, 0.0));
}

void main() {
  // texto
  float textInside = clamp(texture(tex, vUv).r * vParams.x + vParams.y, 0.0, 1.0);

  // retângulo
  vec2 size = vParams.xy;
  float r = vParams.z;
  float feather = max(vParams.w, 1.0);
  vec2 halfShape = size * 0.5 - vec2(feather - 1.0);
  vec2 p = (vUv - vec2(0.5)) * size;
  vec2 q = abs(p) - (halfShape - vec2(r));
  float d = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
  float rectInside = clamp(0.5 - d / feather, 0.0, 1.0);

  // anel / arco
  float thick = vParams.y;
  float span = clamp(vParams.z, 0.0, 1.0);
  vec2 pr = (vUv - vec2(0.5)) * vParams.x;
  float radius = vParams.x * 0.5 - thick * 0.5 - 1.0;
  float ring = abs(length(pr) - radius) - thick * 0.5;
  float turn = fract(atan2Fast(pr.x, -pr.y) / 6.28318548 + 1.0);
  float endAngle = span * 6.28318548;
  vec2 capA = vec2(0.0, -radius), capB = vec2(sin(endAngle), -cos(endAngle)) * radius;
  float cap = min(length(pr - capA), length(pr - capB)) - thick * 0.5;
  // anel completo (span 1): dentro sempre, sem depender do ângulo (no Xbox o teste turn <= 1 falhava e só as pontas apareciam)
  float inArc = max(step(turn, span), step(0.999, span));
  float arcD = mix(cap, min(ring, cap), inArc);
  float ringInside = clamp(0.5 - arcD, 0.0, 1.0) * step(0.001, span);

  float isText = step(vParams.w, -2.5);
  float isRing = step(vParams.w, -0.5) * (1.0 - isText);
  float inside = mix(mix(rectInside, ringInside, isRing), textInside, isText);
  outColor = vec4(vColor.rgb, vColor.a * inside);
}
