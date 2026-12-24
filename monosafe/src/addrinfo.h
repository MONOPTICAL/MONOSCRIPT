#pragma once
#include "memory.h"
#include <functional>
#include <set>

namespace monosafe {
struct Field {
    std::string name, type;
    unsigned offset, width, count;
};
using Layouts = std::map<std::string,std::vector<Field>>; // @repr(C) структура -> её поля

// Список адресов, который вернул getaddrinfo. Все его узлы живы, если вызов вернул 0, и до freeaddrinfo.
// nodes это переменные, в которых бывает только null или узел этого списка, entries это копии узлов
struct AddressList {
    const CallNode* query = nullptr;
    std::string head;
    std::set<std::string> nodes, entries;
    std::string address, length, next; // Как поля названы в структуре пользователя
    unsigned lengthWidth = 0;
};

void children(const Node& n, const std::function<void(const Node&)>& visit);
bool callsC(const Node& n, const std::map<std::string,std::string>& external, const std::string& symbol);
// "entry.next" для чтения поля переменной, иначе пусто
std::string fieldOf(const Node& n);
std::optional<AddressList> findAddressList(const FunctionNode& fn, const std::map<std::string,std::string>& external,
                                           const Layouts& layouts, bool windows);
}
