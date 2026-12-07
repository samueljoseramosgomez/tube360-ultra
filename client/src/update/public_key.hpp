#pragma once
#include "common.hpp"
namespace updates {
#ifdef TUBE360_UPDATE_TEST_CONFIG
inline constexpr const char* publicKeyHex = TUBE360_UPDATE_TEST_KEY;
#else
inline constexpr const char* publicKeyHex = "4fc383be545414b59cc725739834b97257f641cf440b83314022c7f904dca95b";
#endif
// Tube360 Ultra: as regras de acesso ao YouTube continuam assinadas pelo projeto original (publicKeyHex), mas as
// versões do app vêm do fork e são assinadas com a chave dele (a privada fica fora do repositório).
#ifdef TUBE360_UPDATE_TEST_CONFIG
inline constexpr const char* appKeyHex = TUBE360_UPDATE_TEST_KEY;
#else
inline constexpr const char* appKeyHex = "a20ba398e95ba1c7edc4e72ea9a2dbba04f4f0076be8a9fded5771d972bb7c3b";
#endif
}
