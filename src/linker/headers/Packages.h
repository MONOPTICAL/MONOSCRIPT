#pragma once
#include "../../lexer/headers/Token.h"
#include <string>
#include <vector>

namespace project { struct Package; }

// Имена зависимости живут под именем её пакета: Item из utils для всех это utils.Item.
// Делается это на токенах, до разбора. Семантика и кодген видят обычное имя, в котором просто есть точка.
//
//   внутри utils    [struct]Item, Item()          -> utils.Item, utils.Item()
//   снаружи         три токена utils . Item       -> один токен utils.Item
//
// Функции внутри пакета не трогаем: они и так свои у каждого модуля, а имя utils.f даёт импорт.
namespace packages {
void qualify(std::vector<std::vector<Token>>& rows, const std::string& file, const project::Package* owner);
}
