#pragma once
// Generado por tools/gen-android-icons.py a partir de mockups/barra-android-interactiva.html. No editar a mano.
namespace aicons {
// Grupos de animación (iguales a las clases CSS de la maqueta).
enum Group { STATIC = 0, SPIN = 1, WAVE1 = 2, WAVE2 = 3, STAR1 = 4, STAR2 = 5, STAR3 = 6, THUMBUP = 7, THUMBDN = 8, TDOT1 = 9, TDOT2 = 10, TDOT3 = 11, NEEDLE = 12, CCBLINK = 13, RING = 14, REP = 15 };
struct Stroke { int group; bool closed, fill; int count; const float* xy; };
struct Dot { int group; float x, y, r; };
struct Icon { const Stroke* strokes; int strokeCount; const Dot* dots; int dotCount; };
inline constexpr float cc_0[] = {5.000f, 6.000f, 19.000f, 6.000f, 19.390f, 6.038f, 19.765f, 6.152f, 20.111f, 6.337f, 20.414f, 6.586f, 20.663f, 6.889f, 20.848f, 7.235f, 20.962f, 7.610f, 21.000f, 8.000f, 21.000f, 16.000f, 20.962f, 16.390f, 20.848f, 16.765f, 20.663f, 17.111f, 20.414f, 17.414f, 20.111f, 17.663f, 19.765f, 17.848f, 19.390f, 17.962f, 19.000f, 18.000f, 5.000f, 18.000f, 4.610f, 17.962f, 4.235f, 17.848f, 3.889f, 17.663f, 3.586f, 17.414f, 3.337f, 17.111f, 3.152f, 16.765f, 3.038f, 16.390f, 3.000f, 16.000f, 3.000f, 8.000f, 3.038f, 7.610f, 3.152f, 7.235f, 3.337f, 6.889f, 3.586f, 6.586f, 3.889f, 6.337f, 4.235f, 6.152f, 4.610f, 6.038f, 5.000f, 6.000f};
inline constexpr float cc_1[] = {10.000f, 10.500f, 9.661f, 10.259f, 9.279f, 10.093f, 8.871f, 10.009f, 8.455f, 10.012f, 8.048f, 10.101f, 7.669f, 10.273f, 7.333f, 10.519f, 7.056f, 10.829f, 6.849f, 11.190f, 6.720f, 11.586f, 6.677f, 12.000f, 6.720f, 12.414f, 6.849f, 12.810f, 7.056f, 13.171f, 7.333f, 13.481f, 7.669f, 13.727f, 8.048f, 13.899f, 8.455f, 13.988f, 8.871f, 13.991f, 9.279f, 13.907f, 9.661f, 13.741f, 10.000f, 13.500f};
inline constexpr float cc_2[] = {16.000f, 10.500f, 15.661f, 10.259f, 15.279f, 10.093f, 14.871f, 10.009f, 14.455f, 10.012f, 14.048f, 10.101f, 13.669f, 10.273f, 13.333f, 10.519f, 13.056f, 10.829f, 12.849f, 11.190f, 12.720f, 11.586f, 12.677f, 12.000f, 12.720f, 12.414f, 12.849f, 12.810f, 13.056f, 13.171f, 13.333f, 13.481f, 13.669f, 13.727f, 14.048f, 13.899f, 14.455f, 13.988f, 14.871f, 13.991f, 15.279f, 13.907f, 15.661f, 13.741f, 16.000f, 13.500f};
inline constexpr Stroke cc_strokes[] = {{0, true, false, 37, cc_0}, {13, false, false, 23, cc_1}, {13, false, false, 23, cc_2}};
inline constexpr float gear_0[] = {15.000f, 12.000f, 14.925f, 12.668f, 14.703f, 13.302f, 14.345f, 13.870f, 13.870f, 14.345f, 13.302f, 14.703f, 12.668f, 14.925f, 12.000f, 15.000f, 11.332f, 14.925f, 10.698f, 14.703f, 10.130f, 14.345f, 9.655f, 13.870f, 9.297f, 13.302f, 9.075f, 12.668f, 9.000f, 12.000f, 9.075f, 11.332f, 9.297f, 10.698f, 9.655f, 10.130f, 10.130f, 9.655f, 10.698f, 9.297f, 11.332f, 9.075f, 12.000f, 9.000f, 12.668f, 9.075f, 13.302f, 9.297f, 13.870f, 9.655f, 14.345f, 10.130f, 14.703f, 10.698f, 14.925f, 11.332f};
inline constexpr float gear_1[] = {12.000f, 2.000f, 12.000f, 5.000f};
inline constexpr float gear_2[] = {12.000f, 19.000f, 12.000f, 22.000f};
inline constexpr float gear_3[] = {2.000f, 12.000f, 5.000f, 12.000f};
inline constexpr float gear_4[] = {19.000f, 12.000f, 22.000f, 12.000f};
inline constexpr float gear_5[] = {4.900f, 4.900f, 7.000f, 7.000f};
inline constexpr float gear_6[] = {17.000f, 17.000f, 19.100f, 19.100f};
inline constexpr float gear_7[] = {4.900f, 19.100f, 7.000f, 17.000f};
inline constexpr float gear_8[] = {17.000f, 7.000f, 19.100f, 4.900f};
inline constexpr Stroke gear_strokes[] = {{1, true, false, 28, gear_0}, {1, false, false, 2, gear_1}, {1, false, false, 2, gear_2}, {1, false, false, 2, gear_3}, {1, false, false, 2, gear_4}, {1, false, false, 2, gear_5}, {1, false, false, 2, gear_6}, {1, false, false, 2, gear_7}, {1, false, false, 2, gear_8}};
inline constexpr float sound_0[] = {4.000f, 9.000f, 8.000f, 9.000f, 13.000f, 5.000f, 13.000f, 19.000f, 8.000f, 15.000f, 4.000f, 15.000f};
inline constexpr float sound_1[] = {16.000f, 9.000f, 16.515f, 9.549f, 16.918f, 10.184f, 17.195f, 10.884f, 17.337f, 11.624f, 17.337f, 12.376f, 17.195f, 13.116f, 16.918f, 13.816f, 16.515f, 14.451f, 16.000f, 15.000f};
inline constexpr float sound_2[] = {18.500f, 6.500f, 19.516f, 7.658f, 20.275f, 8.999f, 20.743f, 10.467f, 20.901f, 12.000f, 20.743f, 13.533f, 20.275f, 15.001f, 19.516f, 16.342f, 18.500f, 17.500f};
inline constexpr Stroke sound_strokes[] = {{0, true, true, 6, sound_0}, {2, false, false, 10, sound_1}, {3, false, false, 9, sound_2}};
inline constexpr float moon_0[] = {20.000f, 14.000f, 19.358f, 15.512f, 18.420f, 16.862f, 17.227f, 17.991f, 15.827f, 18.852f, 14.282f, 19.410f, 12.655f, 19.640f, 11.015f, 19.533f, 9.432f, 19.093f, 7.972f, 18.339f, 6.697f, 17.303f, 5.661f, 16.028f, 4.907f, 14.568f, 4.467f, 12.985f, 4.360f, 11.345f, 4.590f, 9.718f, 5.148f, 8.173f, 6.009f, 6.773f, 7.138f, 5.580f, 8.488f, 4.642f, 10.000f, 4.000f, 9.070f, 5.149f, 8.399f, 6.466f, 8.016f, 7.894f, 7.939f, 9.370f, 8.170f, 10.830f, 8.700f, 12.210f, 9.505f, 13.450f, 10.550f, 14.495f, 11.790f, 15.300f, 13.170f, 15.830f, 14.630f, 16.061f, 16.106f, 15.984f, 17.534f, 15.601f, 18.851f, 14.930f, 20.000f, 14.000f};
inline constexpr float moon_1[] = {18.000f, 3.000f, 18.000f, 5.000f};
inline constexpr float moon_2[] = {17.000f, 4.000f, 19.000f, 4.000f};
inline constexpr float moon_3[] = {21.000f, 7.000f, 21.000f, 8.600f};
inline constexpr float moon_4[] = {20.200f, 7.800f, 21.800f, 7.800f};
inline constexpr float moon_5[] = {15.000f, 7.000f, 15.000f, 8.400f};
inline constexpr float moon_6[] = {14.300f, 7.700f, 15.700f, 7.700f};
inline constexpr Stroke moon_strokes[] = {{0, true, false, 36, moon_0}, {4, false, false, 2, moon_1}, {4, false, false, 2, moon_2}, {5, false, false, 2, moon_3}, {5, false, false, 2, moon_4}, {6, false, false, 2, moon_5}, {6, false, false, 2, moon_6}};
inline constexpr float like_0[] = {7.000f, 11.000f, 7.000f, 20.000f, 4.000f, 20.000f, 4.000f, 11.000f};
inline constexpr float like_1[] = {7.000f, 11.000f, 11.000f, 4.000f, 11.370f, 3.829f, 11.767f, 3.737f, 12.175f, 3.727f, 12.576f, 3.799f, 12.954f, 3.952f, 13.293f, 4.178f, 13.579f, 4.468f, 13.801f, 4.811f, 13.948f, 5.191f, 14.016f, 5.593f, 14.000f, 6.000f, 13.000f, 10.000f, 19.000f, 10.000f, 19.390f, 10.038f, 19.765f, 10.152f, 20.111f, 10.337f, 20.414f, 10.586f, 20.663f, 10.889f, 20.848f, 11.235f, 20.962f, 11.610f, 21.000f, 12.000f, 19.000f, 19.000f, 18.773f, 19.323f, 18.487f, 19.595f, 18.153f, 19.806f, 17.784f, 19.946f, 17.395f, 20.012f, 17.000f, 20.000f, 7.000f, 20.000f};
inline constexpr Stroke like_strokes[] = {{7, true, true, 4, like_0}, {7, false, true, 31, like_1}};
inline constexpr float dislike_0[] = {7.000f, 13.000f, 7.000f, 4.000f, 4.000f, 4.000f, 4.000f, 13.000f};
inline constexpr float dislike_1[] = {7.000f, 13.000f, 11.000f, 20.000f, 11.370f, 20.171f, 11.767f, 20.263f, 12.175f, 20.273f, 12.576f, 20.201f, 12.954f, 20.048f, 13.293f, 19.822f, 13.579f, 19.532f, 13.801f, 19.189f, 13.948f, 18.809f, 14.016f, 18.407f, 14.000f, 18.000f, 13.000f, 14.000f, 19.000f, 14.000f, 19.390f, 13.962f, 19.765f, 13.848f, 20.111f, 13.663f, 20.414f, 13.414f, 20.663f, 13.111f, 20.848f, 12.765f, 20.962f, 12.390f, 21.000f, 12.000f, 19.000f, 5.000f, 18.773f, 4.677f, 18.487f, 4.405f, 18.153f, 4.194f, 17.784f, 4.054f, 17.395f, 3.988f, 17.000f, 4.000f, 7.000f, 4.000f};
inline constexpr Stroke dislike_strokes[] = {{8, true, true, 4, dislike_0}, {8, false, true, 31, dislike_1}};
inline constexpr float chat_0[] = {4.000f, 18.000f, 5.500f, 14.500f, 5.375f, 12.840f, 5.596f, 11.190f, 6.153f, 9.622f, 7.023f, 8.203f, 8.168f, 6.995f, 9.538f, 6.049f, 11.075f, 5.408f, 12.710f, 5.099f, 14.374f, 5.135f, 15.995f, 5.514f, 17.502f, 6.220f, 18.831f, 7.224f, 19.923f, 8.480f, 20.731f, 9.935f, 21.221f, 11.526f, 21.371f, 13.184f, 21.174f, 14.837f, 20.640f, 16.413f, 19.791f, 17.845f, 18.664f, 19.070f, 17.309f, 20.036f, 15.782f, 20.700f, 14.151f, 21.033f, 12.487f, 21.022f, 10.861f, 20.667f, 9.343f, 19.983f, 8.000f, 19.000f};
inline constexpr Stroke chat_strokes[] = {{0, true, false, 29, chat_0}};
inline constexpr Dot chat_dots[] = {{9, 8.500f, 12.000f, 0.900f}, {10, 12.000f, 12.000f, 0.900f}, {11, 15.500f, 12.000f, 0.900f}};
inline constexpr float gauge_0[] = {4.000f, 17.000f, 4.175f, 15.337f, 4.692f, 13.746f, 5.528f, 12.298f, 6.647f, 11.055f, 8.000f, 10.072f, 9.528f, 9.392f, 11.164f, 9.044f, 12.836f, 9.044f, 14.472f, 9.392f, 16.000f, 10.072f, 17.353f, 11.055f, 18.472f, 12.298f, 19.308f, 13.746f, 19.825f, 15.337f, 20.000f, 17.000f};
inline constexpr float gauge_1[] = {12.000f, 17.000f, 12.000f, 10.000f};
inline constexpr Stroke gauge_strokes[] = {{0, false, false, 16, gauge_0}, {12, false, false, 2, gauge_1}};
inline constexpr float repeat_0[] = {4.000f, 11.000f, 4.000f, 9.000f, 4.058f, 8.415f, 4.228f, 7.852f, 4.506f, 7.333f, 4.879f, 6.879f, 5.333f, 6.506f, 5.852f, 6.228f, 6.415f, 6.058f, 7.000f, 6.000f, 19.000f, 6.000f, 16.000f, 3.000f};
inline constexpr float repeat_1[] = {20.000f, 13.000f, 20.000f, 15.000f, 19.942f, 15.585f, 19.772f, 16.148f, 19.494f, 16.667f, 19.121f, 17.121f, 18.667f, 17.494f, 18.148f, 17.772f, 17.585f, 17.942f, 17.000f, 18.000f, 5.000f, 18.000f, 8.000f, 21.000f};
inline constexpr Stroke repeat_strokes[] = {{15, false, false, 12, repeat_0}, {15, false, false, 12, repeat_1}};
inline constexpr float user_0[] = {21.000f, 12.000f, 20.774f, 14.003f, 20.109f, 15.905f, 19.036f, 17.611f, 17.611f, 19.036f, 15.905f, 20.109f, 14.003f, 20.774f, 12.000f, 21.000f, 9.997f, 20.774f, 8.095f, 20.109f, 6.389f, 19.036f, 4.964f, 17.611f, 3.891f, 15.905f, 3.226f, 14.003f, 3.000f, 12.000f, 3.226f, 9.997f, 3.891f, 8.095f, 4.964f, 6.389f, 6.389f, 4.964f, 8.095f, 3.891f, 9.997f, 3.226f, 12.000f, 3.000f, 14.003f, 3.226f, 15.905f, 3.891f, 17.611f, 4.964f, 19.036f, 6.389f, 20.109f, 8.095f, 20.774f, 9.997f};
inline constexpr float user_1[] = {15.000f, 10.000f, 14.925f, 10.668f, 14.703f, 11.302f, 14.345f, 11.870f, 13.870f, 12.345f, 13.302f, 12.703f, 12.668f, 12.925f, 12.000f, 13.000f, 11.332f, 12.925f, 10.698f, 12.703f, 10.130f, 12.345f, 9.655f, 11.870f, 9.297f, 11.302f, 9.075f, 10.668f, 9.000f, 10.000f, 9.075f, 9.332f, 9.297f, 8.698f, 9.655f, 8.130f, 10.130f, 7.655f, 10.698f, 7.297f, 11.332f, 7.075f, 12.000f, 7.000f, 12.668f, 7.075f, 13.302f, 7.297f, 13.870f, 7.655f, 14.345f, 8.130f, 14.703f, 8.698f, 14.925f, 9.332f};
inline constexpr float user_2[] = {6.500f, 18.000f, 7.063f, 16.988f, 7.810f, 16.103f, 8.713f, 15.379f, 9.738f, 14.841f, 10.848f, 14.510f, 12.000f, 14.398f, 13.152f, 14.510f, 14.262f, 14.841f, 15.287f, 15.379f, 16.190f, 16.103f, 16.937f, 16.988f, 17.500f, 18.000f};
inline constexpr Stroke user_strokes[] = {{14, true, false, 28, user_0}, {0, true, false, 28, user_1}, {0, false, false, 13, user_2}};
inline constexpr float send_0[] = {21.000f, 3.000f, 14.200f, 21.000f, 10.400f, 13.600f, 3.000f, 9.800f};
inline constexpr float send_1[] = {21.000f, 3.000f, 10.400f, 13.600f};
inline constexpr Stroke send_strokes[] = {{0, true, false, 4, send_0}, {0, false, false, 2, send_1}};
// Orden: cc, gear, sound, moon, like, dislike, chat, gauge, repeat, user, send (a mano: avion de papel)
inline constexpr Icon icons[] = {{cc_strokes, 3, nullptr, 0}, {gear_strokes, 9, nullptr, 0}, {sound_strokes, 3, nullptr, 0}, {moon_strokes, 7, nullptr, 0}, {like_strokes, 2, nullptr, 0}, {dislike_strokes, 2, nullptr, 0}, {chat_strokes, 1, chat_dots, 3}, {gauge_strokes, 2, nullptr, 0}, {repeat_strokes, 2, nullptr, 0}, {user_strokes, 3, nullptr, 0}, {send_strokes, 2, nullptr, 0}};
}
