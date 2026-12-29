#include "db/GrowthParseGlobal.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "atn/ValueNode.h"
#include "atn/VariableNode.h"
#include "db/Growth.h"

#include <stdlib.h>
#include <string.h>

namespace db {

static const char* const sFileName = "/boot/growth_curve.csv";
static GrowthCurve* sGrowthCurves;
static int sGrowthCurveNum;

atn::BaseNode* GrowthParseGlobal::CreateLeaf(const char* text) {
    if (strcmp(text, "Level") == 0) {
        atn::VariableNode* node = CreateVariable();
        node->SetVariable(mLevel);
        return node;
    }
    atn::ValueNode* node = CreateValue();
    node->SetValue(atn::atof(text));
    return node;
}

inline void GrowthParse::Read(atn::Csv& csv, GrowthParseGlobal& tree) {
    tree.mLevel = &mLevel;
    tree.Parse(csv.GetNextCell());
    mFormula.Set(&tree);
}

void LoadGrowthCurve() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    GrowthParseGlobal tree;

    if (sGrowthCurves == 0) {
        if (strcmp(csv.GetNextCell(), "Version") == 0) {
            atoi(csv.GetNextCell());
        }
        csv.NextLine();

        while (csv.NextLine()) {
            if (strcmp(csv.GetNextCell(), "") != 0) {
                num++;
            }
        }
        sGrowthCurves = new (MEMORY_TAG_3, "", "", 0) GrowthCurve[num];
        sGrowthCurveNum = num;

        csv.SetData(data, size);
        csv.NextLine();
        int index = 0;
        while (csv.NextLine()) {
            const char* cell = csv.GetNextCell();
            if (strlen(cell) != 0) {
                GrowthCurve& curve = sGrowthCurves[index];
                curve.mId = atoi(cell);
                csv.GetNextCell();
                curve.mMaxHP.Read(csv, tree);
                curve.mAtk.Read(csv, tree);
                curve.mMAtk.Read(csv, tree);
                curve.mDef.Read(csv, tree);
                curve.mMDef.Read(csv, tree);
                curve.mAgi.Read(csv, tree);
                index++;
            }
        }
    }

    atn::Loader::sInstance->FreeFile(data);
}

GrowthParseGlobal::~GrowthParseGlobal() {}

GrowthCurve::~GrowthCurve() {}

GrowthParse::~GrowthParse() {}

GrowthCurve* GetGrowthCurve(int id) {
    for (int i = 0; i < sGrowthCurveNum; i++) {
        if (id == sGrowthCurves[i].mId) {
            return &sGrowthCurves[i];
        }
    }
    return 0;
}

GrowthCurve::GrowthCurve() : mId(0) {}

}  // namespace db
