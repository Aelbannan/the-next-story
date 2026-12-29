#include "Sword.h"

Sword::Sword(int category, int number, int c, CharaTask* owner, int unused)
    : Arms(category, number, c, owner, unused) {}

Sword::~Sword() {}

int Sword::IsLoading() {
    int result = 0;
    if (Arms::IsLoading()) {
        result = 1;
    }
    return result;
}

void Sword::VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId) {}
