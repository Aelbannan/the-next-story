#pragma once
#ifndef LOADSETABLETASK_H
#define LOADSETABLETASK_H

#include "GimmickManager.h"
#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/LH_Binary.h"
#include "atn/StringUtil.h"
#include "atn/Task.h"
#include "std/basic_string.h"

#include <boost/function.hpp>
#include <boost/tokenizer.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// sizeof 0x68. Creator 0x803EEB78, constructor 0x803EEC64, destructor 0x803EF4DC, vtable 0x8078CA78.
class LoadSeTableTask : public atn::Task {
public:
    typedef boost::function<void(const gmk::SeTable&)> Callback;

    static LoadSeTableTask* SetTask(atn::Task* parent, const char* fileName, Callback callback) {
        return new (MEMORY_TAG_1, "", "", 0) LoadSeTableTask(parent, fileName, callback);
    }

    LoadSeTableTask(atn::Task* parent, const char* fileName, Callback callback)
        : atn::Task(parent), mFile(), mCallback(callback), mLoaded(0) {
        mFile.LoadRequest(fileName);
    }

    virtual bool Query() {
        if (mFile.IsLoading()) {
            return false;
        }
        if (mLoaded == 0) {
            Load(mFile.GetBuffer(), mFile.GetSize());
            mFile.Release();
            mLoaded = 1;
        }
        return IsChildTaskAllQueried();
    }

    // Inlined in Query, the name is descriptive. The calls that stay in 0x803EEEDC and those that do not show the two
    // levels, and the size is read before the buffer because the arguments are evaluated from the right.
    void Load(const char* buf, unsigned int size) {
        atn::Csv csv(buf, size);
        csv.SetData(buf, size);
        while (csv.NextLine()) {
            const char* cell = csv.GetNextCell();
            if (cell[0] != '\0') {
                continue;
            }
            cell = csv.GetNextCell();
            if (strcmp(cell, "include") == 0) {
                char fileName[256];
                sprintf(fileName, "/database/gimmick/%s.csv", csv.GetNextCell());
                LoadSeTableTask::SetTask(this, fileName, mCallback);
            } else {
                gmk::SeTable data;
                data.mGimmickId = atoi(cell + 2) * 1000 + atoi(cell + 6);
                csv.GetNextCell();
                data.mOldState = atoi(csv.GetNextCell());
                data.mState = atoi(csv.GetNextCell());
                data.mFrame = atoi(csv.GetNextCell());
                data.mName = csv.GetNextCell();
                data.mOffset.x = atn::atof(csv.GetNextCell());
                data.mOffset.y = atn::atof(csv.GetNextCell());
                data.mOffset.z = atn::atof(csv.GetNextCell());
                data.mVolume = atn::atof(csv.GetNextCell());
                data.mNodeCrc = atn::crc32(csv.GetNextCell());
                std::string flagsStr(csv.GetNextCell());
                typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
                Tokenizer tokens(flagsStr, boost::char_separator<char>(":"));
                for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); it++) {
                    if (*it == "2D") {
                        data.mFlags |= gmk::SeTable::FLAG_2D;
                    } else if (*it == "LOOP") {
                        data.mFlags |= gmk::SeTable::FLAG_LOOP;
                    } else if (*it == "FADEIN") {
                        data.mFlags |= gmk::SeTable::FLAG_FADE_IN;
                    } else if (*it == "PITCHUP") {
                        data.mFlags |= gmk::SeTable::FLAG_PITCH_UP;
                    } else if (*it == "PITCHDOWN") {
                        data.mFlags |= gmk::SeTable::FLAG_PITCH_DOWN;
                    } else if (*it == "CONTINUE") {
                        data.mFlags |= gmk::SeTable::FLAG_KEEP;
                    }
                }
                data.mDistance = atoi(csv.GetNextCell());
                mCallback(data);
            }
        }
    }

    atn::LH_Binary mFile;  // +0x48, constructed at 0x803EECA4
    Callback mCallback;    // +0x50, callback copied from the constructor argument (0x803EECDC)
    int mLoaded;           // +0x64, 0x803EECEC
};

#endif  // LOADSETABLETASK_H
