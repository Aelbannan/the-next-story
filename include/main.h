#pragma once
#ifndef MAIN_H
#define MAIN_H

namespace atn {
class Task;
}  // namespace atn

extern atn::Task* gRootTask;     // parent of the tasks that always exist, the name is descriptive

#endif  // MAIN_H
