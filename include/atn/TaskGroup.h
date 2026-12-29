#pragma once
#ifndef ATN_TASKGROUP_H
#define ATN_TASKGROUP_H

#include "atn/Task.h"
#include "atn/static_vector.h"

namespace atn {

// Class names from LastWorld_tools.rso: atn::TaskGroup<T, N>, atn::D2A_TaskGroup<T, N> and
// atn::D2A_TaskInstanceGroup<T, N>. The debug symbols there have the four levels of the members of gmk::ItemSlotAnime.
// Every method is inlined in the game; their names are descriptive.
template <typename T, int N>
class TaskGroup : public static_vector<T, N> {
public:
    // The loops of MP::D2AMpMenuSetRule::Draw convert their unsigned index to int, those of a
    // static_vector (0x80445130) do not.
    T& operator[](int index) { return static_vector<T, N>::operator[](index); }

    // Unlike the base, this one ignores tasks that do not fit (0x804CD9E4).
    void push_back(const T& task) {
        T item = task;
        if (!this->full()) {
            static_vector<T, N>::push_back(item);
        }
    }

    void SetTaskPause(int pause) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetTaskPause(pause);
            }
        }
    }

    void FreezeTask() {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->FreezeTask();
            }
        }
    }
};

template <typename T, int N>
class D2A_TaskGroup : public TaskGroup<T, N> {
public:
    void SetLoop(int loop) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetLoop(loop);
            }
        }
    }
    void SetTimerStep(float step) {
        for (int i = 0; i < this->size(); i++) {
            (*this)[i]->SetTimerStep(step);
        }
    }
    void Freeze() {
        for (int i = 0; i < this->size(); i++) {
            (*this)[i]->Freeze();
        }
    }
    void Melt() {
        for (int i = 0; i < this->size(); i++) {
            (*this)[i]->Melt();
        }
    }
};

// Group of D2A_TaskInstance, as in gmk::ItemSlotAnime. The loops are inlined in
// gmk::ItemSlot::IsLoading, StopSlot and others.
template <typename T, int N>
class D2A_TaskInstanceGroup : public D2A_TaskGroup<T, N> {
public:
    // Not push_back of TaskGroup: gmk::ItemSlot::IsLoading shows an argument that is passed by value.
    void Add(T task) {
        if (!this->full()) {
            static_vector<T, N>::push_back(task);
        }
    }
    void SetPlaying(int playing) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetPlaying(playing);
            }
        }
    }
    void SetTimer(float timer) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetTimer(timer);
            }
        }
    }
    void SetStep(float step) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetStep(step);
            }
        }
    }
    // The next two are inlined in gmk::DropItem::Draw.
    void SetVariableString(const char* name, const wchar_t* text) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetVariableString(name, text);
            }
        }
    }
    void SetVariableColor(const char* name, float value, int index) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetVariableColor(name, value, index);
            }
        }
    }
    void SetVariablePos(const char* name, float value, int index) {
        for (T* it = this->begin(); it != this->end(); ++it) {
            if (*it != 0) {
                (*it)->SetVariablePos(name, value, index);
            }
        }
    }
};

}  // namespace atn

#endif  // ATN_TASKGROUP_H
