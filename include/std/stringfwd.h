#pragma once
#ifndef STD_STRINGFWD_H
#define STD_STRINGFWD_H

namespace std {

template <class T>
class allocator;

// Declarations of the string without its members, as in <stringfwd> of the MSL library. <vector> needs only these: in
// Event/Section and Event/DebugDisplay the allocator of a vector stands before the one of the string.
template <typename charT>
struct char_traits;

template <typename charT, typename traits = char_traits<charT>, typename Allocator = allocator<charT> >
class basic_string;

}  // namespace std

#endif  // STD_STRINGFWD_H
