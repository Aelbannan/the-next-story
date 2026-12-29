#pragma once
#ifndef EVENT_FULLNAME_H
#define EVENT_FULLNAME_H

#include "std/basic_string.h"

namespace Event {

class Action;
class Channel;
class Cut;
class Label;
class Section;

// Names of the owners of an object and its own, with dots between them.
// Removed by the linker, the names are not proven.
// Not members of the classes: in Event/Section.cpp the string stands behind the classes (the allocator of the channels
// at 0x807940A0 comes before the one of the string at 0x807940BC), a member that returns a string would name it before.
std::string GetFullName(const Action* action);
std::string GetFullName(const Channel* channel);
std::string GetFullName(const Cut* cut);
std::string GetFullName(const Label* label);
std::string GetFullName(const Section* section);

}  // namespace Event

#endif  // EVENT_FULLNAME_H
