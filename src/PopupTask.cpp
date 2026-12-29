#include "PopupTask.h"

#include <stdlib.h>
#include <wchar.h>

#include "CharaTask.h"
#include "Config.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "Random.h"
#include "SetConfig.h"
#include "atn/MathConstant.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"

PopupTask* PopupTask::instance_;

// 0x8054A6EC
PopupTask* PopupTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) PopupTask(parent);
    }
    return instance_;
}

// 0x8054A754
PopupTask::PopupTask(atn::Task* parent) : atn::Task(parent), mIsLoaded(0) {
    mCombo.mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_combo.d2a", 0);
    mCombo.mTask->SetTaskPause(1);
    mCombo.mTask->SetVisible(0);
    mCritical.mTask = 0;
    for (int i = 0; i < 3; i++) {
        mSkill[i].mTask = 0;
    }
    for (int i = 0; i < 11; i++) {
        mDamage[i].mTask = 0;
    }
    for (int i = 0; i < 3; i++) {
        mExp[i].mTask = 0;
    }
    mBoost.mTask = 0;
    mPowered.mTask = 0;
    mElement.mTask = 0;
}

// 0x8054A924
PopupTask::~PopupTask() { instance_ = 0; }

// 0x8054A9AC
void PopupTask::LoadLayouts() {
    if (mIsLoaded == 0) {
        mIsLoaded = 1;
        mCritical.mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_critical.d2a", 0);
        mCritical.mTask->SetTaskPause(1);
        mCritical.mTask->SetVisible(0);
        mCritical.mTask->SetLoop(0);
        mSkill[SKILL_WEAPON].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_weapon_skill.d2a", 0);
        mSkill[SKILL_WEAPON].mTask->SetTaskPause(1);
        mSkill[SKILL_WEAPON].mTask->SetVisible(0);
        mSkill[SKILL_WEAPON].mTask->SetLoop(0);
        mSkill[SKILL_WEAPON].mTask->GetVars().SetVariablePos("basePoint", 3.0f, 2);
        mSkill[SKILL_HEADSHOT].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_headshot.d2a", 0);
        mSkill[SKILL_HEADSHOT].mTask->SetTaskPause(1);
        mSkill[SKILL_HEADSHOT].mTask->SetVisible(0);
        mSkill[SKILL_STEAL].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_steal.d2a", 0);
        mSkill[SKILL_STEAL].mTask->SetLoop(0);
        mSkill[SKILL_STEAL].mTask->SetTaskPause(1);
        mSkill[SKILL_STEAL].mTask->SetVisible(0);
        mSkill[SKILL_STEAL].mTask->SetLoop(0);
        mDamage[DAMAGE_NORMAL].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage.d2a", 0);
        mDamage[DAMAGE_NORMAL].mTask->SetTaskPause(1);
        mDamage[DAMAGE_NORMAL].mTask->SetVisible(0);
        mDamage[DAMAGE_NORMAL].mTask->SetLoop(0);
        mDamage[DAMAGE_GUARD].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_guard.d2a", 0);
        mDamage[DAMAGE_GUARD].mTask->SetTaskPause(1);
        mDamage[DAMAGE_GUARD].mTask->SetVisible(0);
        mDamage[DAMAGE_GUARD].mTask->SetLoop(0);
        mDamage[DAMAGE_FIRE].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_fire.d2a", 0);
        mDamage[DAMAGE_FIRE].mTask->SetTaskPause(1);
        mDamage[DAMAGE_FIRE].mTask->SetVisible(0);
        mDamage[DAMAGE_FIRE].mTask->SetLoop(0);
        mDamage[DAMAGE_ICE].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_ice.d2a", 0);
        mDamage[DAMAGE_ICE].mTask->SetTaskPause(1);
        mDamage[DAMAGE_ICE].mTask->SetVisible(0);
        mDamage[DAMAGE_ICE].mTask->SetLoop(0);
        mDamage[DAMAGE_HOLY].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_holy.d2a", 0);
        mDamage[DAMAGE_HOLY].mTask->SetTaskPause(1);
        mDamage[DAMAGE_HOLY].mTask->SetVisible(0);
        mDamage[DAMAGE_HOLY].mTask->SetLoop(0);
        mDamage[DAMAGE_FOREST].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_forest.d2a", 0);
        mDamage[DAMAGE_FOREST].mTask->SetTaskPause(1);
        mDamage[DAMAGE_FOREST].mTask->SetVisible(0);
        mDamage[DAMAGE_FOREST].mTask->SetLoop(0);
        mDamage[DAMAGE_STAR].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_star.d2a", 0);
        mDamage[DAMAGE_STAR].mTask->SetTaskPause(1);
        mDamage[DAMAGE_STAR].mTask->SetVisible(0);
        mDamage[DAMAGE_STAR].mTask->SetLoop(0);
        mDamage[DAMAGE_DARK].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_dark.d2a", 0);
        mDamage[DAMAGE_DARK].mTask->SetTaskPause(1);
        mDamage[DAMAGE_DARK].mTask->SetVisible(0);
        mDamage[DAMAGE_DARK].mTask->SetLoop(0);
        mDamage[DAMAGE_MY].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_mydamage.d2a", 0);
        mDamage[DAMAGE_MY].mTask->SetTaskPause(1);
        mDamage[DAMAGE_MY].mTask->SetVisible(0);
        mDamage[DAMAGE_MY].mTask->SetLoop(0);
        mDamage[DAMAGE_MY_GUARD].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_mydamage_guard.d2a", 0);
        mDamage[DAMAGE_MY_GUARD].mTask->SetTaskPause(1);
        mDamage[DAMAGE_MY_GUARD].mTask->SetVisible(0);
        mDamage[DAMAGE_MY_GUARD].mTask->SetLoop(0);
        mDamage[DAMAGE_HEAL].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_damage_heal.d2a", 0);
        mDamage[DAMAGE_HEAL].mTask->SetTaskPause(1);
        mDamage[DAMAGE_HEAL].mTask->SetVisible(0);
        mDamage[DAMAGE_HEAL].mTask->SetLoop(0);
        mExp[EXP_NORMAL].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_exp.d2a", 0);
        mExp[EXP_NORMAL].mTask->SetTaskPause(1);
        mExp[EXP_NORMAL].mTask->SetVisible(0);
        mExp[EXP_NORMAL].mTask->SetLoop(0);
        mExp[EXP_SUMMON].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_exp_summon.d2a", 0);
        mExp[EXP_SUMMON].mTask->SetTaskPause(1);
        mExp[EXP_SUMMON].mTask->SetVisible(0);
        mExp[EXP_SUMMON].mTask->SetLoop(0);
        mExp[EXP_BONUS].mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_exp_bonus.d2a", 0);
        mExp[EXP_BONUS].mTask->SetTaskPause(1);
        mExp[EXP_BONUS].mTask->SetVisible(0);
        mExp[EXP_BONUS].mTask->SetLoop(0);
        mBoost.mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_boost.d2a", 0);
        mBoost.mTask->SetTaskPause(1);
        mBoost.mTask->SetVisible(0);
        mBoost.mTask->SetLoop(0);
        mPowered.mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_point_powered.d2a", 0);
        mPowered.mTask->SetTaskPause(1);
        mPowered.mTask->SetVisible(0);
        mPowered.mTask->SetLoop(0);
        mElement.mTask = atn::D2A_Task::SetTask(this, "data/d2anime/ui_element_hit.d2a", 0);
        mElement.mTask->SetTaskPause(1);
        mElement.mTask->SetVisible(0);
        mElement.mTask->SetLoop(0);
    }
}

// 0x8054AF0C
void PopupTask::DeleteLayouts() {
    mIsLoaded = 0;
    mPopups.clear();
    if (mCritical.mTask != 0) {
        mCritical.mTask->DeleteTask();
        mCritical.mTask = 0;
    }
    for (int i = 0; i < 3; i++) {
        if (mSkill[i].mTask != 0) {
            mSkill[i].mTask->DeleteTask();
            mSkill[i].mTask = 0;
        }
    }
    for (int i = 0; i < 11; i++) {
        if (mDamage[i].mTask != 0) {
            mDamage[i].mTask->DeleteTask();
            mDamage[i].mTask = 0;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (mExp[i].mTask != 0) {
            mExp[i].mTask->DeleteTask();
            mExp[i].mTask = 0;
        }
    }
    if (mBoost.mTask != 0) {
        mBoost.mTask->DeleteTask();
        mBoost.mTask = 0;
    }
    if (mPowered.mTask != 0) {
        mPowered.mTask->DeleteTask();
        mPowered.mTask = 0;
    }
    if (mElement.mTask != 0) {
        mElement.mTask->DeleteTask();
        mElement.mTask = 0;
    }
}

// 0x8054B048
bool PopupTask::Query() {
    bool ready = true;
    if (!IsChildTaskAllQueried()) {
        ready = false;
    }
    if (ready) {
        mPopups.clear();
    }
    return ready;
}

// 0x8054B0A0
void PopupTask::Execute() {
    for (PopupText* text = mPopups.begin(); text != mPopups.end();) {
        text->mFrame++;
        if (text->mFrame >= text->mEndFrame) {
            if (text->mCombo != 0) {
                text->mCombo = 0;
            }
            if (text->mCritical != 0) {
                text->mCritical = 0;
            }
            if (text->mSkill != 0) {
                text->mSkill = 0;
            }
            if (text->mDamage != 0) {
                text->mDamage = 0;
            }
            if (text->mExp != 0) {
                text->mExp = 0;
            }
            if (text->mBoost != 0) {
                text->mBoost = 0;
            }
            if (text->mElementHit != 0) {
                text->mElementHit = 0;
            }
            if (text->mHeadshot != 0) {
                text->mHeadshot = 0;
            }
            mPopups.erase(text);
        } else {
            text++;
        }
    }
}

// 0x8054B328
void PopupTask::Draw() {
    float z = 150.0f;
    PlayerTask* player = PlayerManager::Order()->GetCharaTop();
    if (player != 0 && (player->GetCrouch() || (player->GetHide() && player->IsHidingAtSide()))) {
        z = -5.0f;
    }
    for (PopupText* text = mPopups.begin(); text != mPopups.end(); text++) {
        atn::Vector3 position = text->mPosition;
        if (text->mNode != 0) {
            position += text->mNode->GetTranslation();
        }
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        screen += text->mScreenOfs;
        if (screen.z < 0.0f || screen.z > 1.0f) {
            continue;
        }
        float size = 16.0f;
        if (text->mSizeType == SIZE_LARGE) {
            size *= 1.5f;
        } else if (text->mSizeType == SIZE_SMALL) {
            size *= 0.75f;
        }
        float scale = 1.0f;
        if (GameTask::instance_->mActionCamera.mIsRunning != 0 &&
            (text->mType == TYPE_DAMAGE || text->mType == TYPE_SLIP)) {
            scale *= 2.0f;
        }
        size *= scale;
        unsigned int color;
        int value;
        unsigned int alpha = 0xFF000000;
        if ((text->mFlags & AttackInfo::FLAG_POPUP_ON_SCREEN) == AttackInfo::FLAG_POPUP_ON_SCREEN) {
            // The text stays inside a circle around the middle of the screen.
            atn::Vector3 center(atn::GraphicsDevice::instance_->GetWidth() * 0.5f,
                                atn::GraphicsDevice::instance_->GetHeight() * 0.5f, 0.0f);
            float radius = atn::GraphicsDevice::instance_->GetWidth() * 0.9f * 0.5f;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text->mText.c_str(), true, 1, 0.0f);
            atn::Vector3 direction = screen - center;
            if (direction.GetLength() > radius) {
                direction.Normalize();
                screen = direction * radius + center;
            }
            if (screen.x < 30.0f + width) {
                screen.x = 30.0f + width;
            } else if (screen.x > atn::GraphicsDevice::instance_->GetWidth() - (30.0f + width)) {
                screen.x = atn::GraphicsDevice::instance_->GetWidth() - (30.0f + width);
            }
            if (screen.y < 60.0f) {
                screen.y = 60.0f;
            } else if (screen.y > atn::GraphicsDevice::instance_->GetHeight() - (30.0f + size)) {
                screen.y = atn::GraphicsDevice::instance_->GetHeight() - (30.0f + size);
            }
        }
        float x;
        float y = screen.y;
        switch (text->mType) {
        case TYPE_DAMAGE:
        case TYPE_HEAL:
            if ((text->mFlags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED) {
                float fade = 1.0f;
                if (text->mFrame < 10.0f) {
                    fade = text->mFrame / 10.0f;
                } else if (text->mEndFrame - text->mFrame < 10.0f) {
                    fade = (text->mEndFrame - text->mFrame) / 10.0f;
                }
                alpha = (unsigned int)(255.0f * fade) << 24;
            } else {
                float fade = 1.0f;
                if (text->mFrame < 10.0f) {
                    fade = text->mFrame / 10.0f;
                } else if (text->mEndFrame - text->mFrame < 10.0f) {
                    fade = (text->mEndFrame - text->mFrame) / 10.0f;
                }
                alpha = (unsigned int)(255.0f * fade) << 24;
            }
            break;
        case TYPE_CONDITION: {
            float fade = 1.0f;
            float rate = 1.0f;
            float rise = 20.0f;
            if (text->mFrame < 10.0f) {
                fade = text->mFrame / 10.0f;
            } else if (text->mEndFrame - text->mFrame < 10.0f) {
                fade = (text->mEndFrame - text->mFrame) / 10.0f;
            }
            if (text->mEndFrame > 0.0f) {
                rate = text->mFrame / text->mEndFrame;
            }
            rise *= rate;
            alpha = (unsigned int)(160.0f * fade) << 24;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text->mText.c_str(), true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= rise;
            color = 0x33CC00;
            if (text->mType == TYPE_CONDITION) {
                color = text->mValue & 0xFFFFFF;
            }
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, size, size, text->mText.c_str(),
                                                  0xA0000000, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, text->mText.c_str(), color | alpha, true,
                                                  1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            break;
        }
        case TYPE_SLIP: {
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text->mText.c_str(), true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= size * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 1.5f, y, z + 0.0001f, size, size, text->mText.c_str(),
                                                  alpha, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y + 1.5f, z + 0.0001f, size, size, text->mText.c_str(),
                                                  alpha, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x - 1.5f, y, z + 0.0001f, size, size, text->mText.c_str(),
                                                  alpha, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y - 1.5f, z + 0.0001f, size, size, text->mText.c_str(),
                                                  alpha, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, text->mText.c_str(), alpha | 0xFFC040,
                                                  true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            break;
        }
        case TYPE_SURROUND: {
            float fade = 1.0f;
            float rise = 15.0f;
            if (text->mFrame < 6.0f) {
                fade = text->mFrame / 6.0f;
            } else if (text->mEndFrame - text->mFrame < 6.0f) {
                fade = (text->mEndFrame - text->mFrame) / 6.0f;
            }
            rise *= MIN(1.0f, text->mFrame / 6.0f);
            alpha = (unsigned int)(160.0f * fade) << 24;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text->mText.c_str(), true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= rise;
            color = text->mValue & 0xFFFFFF;
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, size, size, text->mText.c_str(),
                                                  0xA0000000, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, text->mText.c_str(), color | alpha, true,
                                                  4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            break;
        }
        case TYPE_SCORE: {
            value = text->mValue;
            float fade = 1.0f;
            float rate = 1.0f;
            float rise = 30.0f;
            if (text->mFrame < 10.0f) {
                fade = text->mFrame / 10.0f;
            } else if (text->mEndFrame - text->mFrame < 10.0f) {
                fade = (text->mEndFrame - text->mFrame) / 10.0f;
            }
            if (text->mEndFrame > 0.0f) {
                rate = text->mFrame / text->mEndFrame;
            }
            rise *= rate;
            alpha = (unsigned int)(240.0f * fade) << 24;
            size *= 3.0f;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text->mText.c_str(), true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            if (value > 0) {
                y -= rise;
            } else {
                y += rise;
            }
            color = 0xFFFFFF;
            if (value <= 0) {
                color = 0x888888;
            }
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, size, size, text->mText.c_str(),
                                                  0xA0000000, true, 4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, text->mText.c_str(), color | alpha, true,
                                                  4, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            break;
        }
        }

        if (text->mBoost != 0) {
            text->mBoost->mTask->SetTimer(text->mFrame);
            text->mBoost->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mBoost->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mBoost->mTask->GetVars().SetVariablePos("basePoint", scale, 2);
            text->mBoost->mTask->GetVars().SetVariablePos("basePoint", scale, 3);
            text->mBoost->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            text->mBoost->mTask->GetVars().SetVariableFloat("data", text->mValue);
            text->mBoost->mTask->AdvanceTimer();
            text->mBoost->mTask->DrawLayout(1);
            y -= 20.0f * scale;
        }

        if (text->mDamage != 0) {
            if (text->mIsShortened != 0 && 10.0f <= text->mFrame - text->mDelayFrame) {
                text->mFrame = (int)text->mEndFrame - 10;
                text->mIsShortened = 0;
            }
            text->mDamage->mTask->SetTimer(MAX(0.0f, text->mFrame - text->mDelayFrame));
            text->mDamage->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mDamage->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mDamage->mTask->GetVars().SetVariablePos("basePoint", scale, 2);
            text->mDamage->mTask->GetVars().SetVariablePos("basePoint", scale, 3);
            text->mDamage->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            text->mDamage->mTask->GetVars().SetVariableString("damage", text->mText.c_str());
            text->mDamage->mTask->GetVars().SetVariableString("damageSub", text->mText.c_str());
            text->mDamage->mTask->AdvanceTimer();
            text->mDamage->mTask->DrawLayout(1);
            y -= 20.0f * scale;
        }

        if (text->mExp != 0) {
            text->mExp->mTask->SetTimer(text->mFrame);
            text->mExp->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mExp->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mExp->mTask->GetVars().SetVariablePos("basePoint", scale, 2);
            text->mExp->mTask->GetVars().SetVariablePos("basePoint", scale, 3);
            text->mExp->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            text->mExp->mTask->GetVars().SetVariableString("damage", text->mText.c_str());
            float width = atn::Font::instance_->GetFontSizeUnicode(20.0f, text->mText.c_str(), true, 4, 0.0f);
            text->mExp->mTask->GetVars().SetVariableFloat("ofs", width);
            text->mExp->mTask->AdvanceTimer();
            text->mExp->mTask->DrawLayout(1);
            y -= 20.0f * scale;
        }

        wchar_t buffer[32];
        if (text->mLevelChange != 0) {
            color = text->mLevelChange > 0 ? 0x7FFF7F : 0xFF0000;
            color |= alpha;
            atn::swprintf(buffer, GameTextList::instance_->GetText(ID_POPUP_LV_RECOVER));
            float width = atn::Font::instance_->GetFontSizeUnicode(size, buffer, true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= size * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, size, size, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, buffer, color, true, 4, 0.0f, false, 0, 0.0f,
                                                  0.0f, 0xFF000000);
        }

        if (text->mCombo != 0) {
            y -= 3.0f;
            text->mCombo->mTask->SetTimer(text->mFrame);
            text->mCombo->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mCombo->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            if (text->mAttacker != 0 && text->mAttacker->IsPlayer()) {
                text->mCombo->mTask->GetVars().SetVariablePos("basePoint", 1.9f, 2);
                text->mCombo->mTask->GetVars().SetVariablePos("basePoint", 1.9f, 3);
            } else {
                text->mCombo->mTask->GetVars().SetVariablePos("basePoint", 1.0f, 2);
                text->mCombo->mTask->GetVars().SetVariablePos("basePoint", 1.0f, 3);
            }
            wchar_t number[4];
            if (text->mComboNum < 100) {
                atn::swprintf(number, L"%d\0", text->mComboNum);
                text->mCombo->mTask->GetVars().SetVariableFloat("showMul", 1.0f);
            } else {
                atn::swprintf(number, L"MAX\0");
                text->mCombo->mTask->GetVars().SetVariableFloat("showMul", 0.0f);
            }
            text->mCombo->mTask->GetVars().SetVariableString("comboNum", number);
            text->mCombo->mTask->GetVars().SetVariableString("comboNum2", number);
            if (text->mComboNum < 10) {
                text->mCombo->mTask->GetVars().SetVariableFloat("ofsX", 18.0f);
            } else {
                text->mCombo->mTask->GetVars().SetVariableFloat("ofsX", 0.0f);
            }
            text->mCombo->mTask->AdvanceTimer();
            text->mCombo->mTask->DrawLayout(1);
            y -= 20.0f;
        }

        if (text->mElementHit != 0) {
            y -= 3.0f;
            text->mElementHit->mTask->SetTimer(text->mFrame);
            text->mElementHit->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mElementHit->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mElementHit->mTask->GetVars().SetVariablePos("basePoint", 1.5f * scale, 2);
            text->mElementHit->mTask->GetVars().SetVariablePos("basePoint", 1.5f * scale, 3);
            text->mElementHit->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            switch (text->mElementColor) {
            case db::SkillBase::ELEMENT_FIRE:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 255.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 155.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 55.0f);
                break;
            case db::SkillBase::ELEMENT_ICE:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 100.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 150.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 200.0f);
                break;
            case db::SkillBase::ELEMENT_FOREST:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 50.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 200.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 50.0f);
                break;
            case db::SkillBase::ELEMENT_HOLY:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 255.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 255.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 200.0f);
                break;
            case db::SkillBase::ELEMENT_STAR:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 0.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 100.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 200.0f);
                break;
            case db::SkillBase::ELEMENT_DARK:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 150.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 50.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 150.0f);
                break;
            default:
                text->mElementHit->mTask->GetVars().SetVariableFloat("colR", 255.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colG", 255.0f);
                text->mElementHit->mTask->GetVars().SetVariableFloat("colB", 255.0f);
                break;
            }
            text->mElementHit->mTask->AdvanceTimer();
            text->mElementHit->mTask->DrawLayout(1);
            y -= 20.0f * scale;
        }

        if (text->mCritical != 0) {
            y -= 3.0f;
            text->mCritical->mTask->SetTimer(text->mFrame);
            text->mCritical->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mCritical->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mCritical->mTask->GetVars().SetVariablePos("basePoint", 1.5f * scale, 2);
            text->mCritical->mTask->GetVars().SetVariablePos("basePoint", 1.5f * scale, 3);
            text->mCritical->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            text->mCritical->mTask->AdvanceTimer();
            text->mCritical->mTask->DrawLayout(1);
            y -= 20.0f * scale;
        }

        if (text->mSkill != 0) {
            y -= 3.0f;
            text->mSkill->mTask->SetTimer(text->mFrame);
            text->mSkill->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mSkill->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mSkill->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            float width = atn::Font::Order()->GetFontSizeUnicode(
                16.0f, text->mSkill->mTask->GetVars().GetVariableString("string0007")->GetValue(0, 0).c_str(), true, 1,
                0.0f);
            width /= 72.0f;
            text->mSkill->mTask->GetVars().SetVariablePos("basePoint", 1.5f * width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0007", 11.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0001", 96.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0002", 63.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0003", 41.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0004", 84.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0004", -35.0f / width, 0);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0005", 72.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0006", -21.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos0008", -15.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos00010", 20.0f / width, 2);
            text->mSkill->mTask->GetVars().SetVariablePos("pos00011", 40.0f / width, 2);
            text->mSkill->mTask->AdvanceTimer();
            text->mSkill->mTask->DrawLayout(1);
            y -= 20.0f;
        }

        if (text->mHeadshot != 0) {
            y -= 3.0f;
            text->mHeadshot->mTask->SetTimer(text->mFrame);
            text->mHeadshot->mTask->GetVars().SetVariablePos("basePoint", screen.x, 0);
            text->mHeadshot->mTask->GetVars().SetVariablePos("basePoint", y, 1);
            text->mHeadshot->mTask->GetVars().SetVariablePos("basePoint", z, 4);
            text->mHeadshot->mTask->AdvanceTimer();
            text->mHeadshot->mTask->DrawLayout(1);
            y -= 20.0f;
        }

        if ((text->mFlags & AttackInfo::FLAG_DIVING) == AttackInfo::FLAG_DIVING) {
            wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_DODGE));
            float height = 0.6f * size;
            float width = atn::Font::instance_->GetFontSizeUnicode(height, buffer, true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= height * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, height, height, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, height, height, buffer, alpha | 0xFFC040, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
        }

        if ((text->mFlags & AttackInfo::FLAG_HIDDEN) != AttackInfo::FLAG_HIDDEN &&
            ((text->mFlags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED ||
             (text->mFlags & AttackInfo::FLAG_NO_DAMAGE) == AttackInfo::FLAG_NO_DAMAGE ||
                                        (text->mFlags & AttackInfo::FLAG_SHIELD) == AttackInfo::FLAG_SHIELD ||
                                        (text->mFlags & AttackInfo::FLAG_PROTECTED) == AttackInfo::FLAG_PROTECTED)) {
            if ((text->mFlags & AttackInfo::FLAG_NO_DAMAGE) == AttackInfo::FLAG_NO_DAMAGE) {
                wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_PERFECT_GUARD));
            } else if ((text->mFlags & AttackInfo::FLAG_SHIELD) == AttackInfo::FLAG_SHIELD) {
                wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_SHIELD_DAMAGE));
            } else if ((text->mFlags & AttackInfo::FLAG_PROTECTED) == AttackInfo::FLAG_PROTECTED) {
                wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_BARRIER_GUARD));
            } else {
                wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_GUARD));
            }
            float height = 0.8f * size;
            float width = atn::Font::instance_->GetFontSizeUnicode(height, buffer, true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= height * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 1.5f, y, z + 0.0001f, height, height, buffer, alpha, true, 4,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y + 1.5f, z + 0.0001f, height, height, buffer, alpha, true, 4,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x - 1.5f, y, z + 0.0001f, height, height, buffer, alpha, true, 4,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y - 1.5f, z + 0.0001f, height, height, buffer, alpha, true, 4,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, height, height, buffer, alpha | 0xFFC040, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
        }

        if ((text->mFlags & AttackInfo::FLAG_COUNTER_HIT) == AttackInfo::FLAG_COUNTER_HIT) {
            wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_GUARD_COUNTER));
            float height = 0.6f * size;
            float width = atn::Font::instance_->GetFontSizeUnicode(height, buffer, true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= height * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 2.0f, y + 2.0f, z, height, height, buffer, 0, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, height, height, buffer, alpha | 0xFFC040, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
        }

        if ((text->mFlags & AttackInfo::FLAG_GUARD_BREAK) == AttackInfo::FLAG_GUARD_BREAK) {
            wcscpy(buffer, GameTextList::instance_->GetText(ID_POPUP_GUARD_BREAK));
            float width = atn::Font::instance_->GetFontSizeUnicode(size, buffer, true, 1, 0.0f);
            x = screen.x - width * 0.5f;
            y -= size * 1.2f;
            atn::DrawHelper::instance_->DrawFontU(x + 1.5f, y, z + 0.0001f, size, size, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y + 1.5f, z + 0.0001f, size, size, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x - 1.5f, y, z + 0.0001f, size, size, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y - 1.5f, z + 0.0001f, size, size, buffer, alpha, true, 4, 0.0f,
                                                  false, 0, 0.0f, 0.0f, 0xFF000000);
            atn::DrawHelper::instance_->DrawFontU(x, y, z, size, size, buffer, alpha | 0xFFC040, true, 4, 0.0f, false,
                                                  0, 0.0f, 0.0f, 0xFF000000);
        }
    }
}

// The sound of a combo gets higher by two semitones with every hit, up to one octave.
// Inlined in PopupTask::AddPopup, the name is descriptive.
static inline float GetComboPitch(int combo) {
    float pitch = 1.0f;
    for (int i = combo - 1; i > 0; i--) {
        pitch *= 1.122462f;
    }
    return MIN(pitch, 2.0f);
}

// 0x8054D798
void PopupTask::AddPopup(int type, const wchar_t* text, const atn::Vector3& position, int value, unsigned int flags,
                         int combo, bool isLevelChanged, CharaTask* attacker, CharaTask* target, int sizeType,
                         int element, int elementColor) {
    if (mPopups.full()) {
        return;
    }
    if (target != 0 && (target->IsPlayer() || target->IsFriend()) &&
        SetConfig::instance_->GetBattleUI().mDrawFriendPopup == 0) {
        return;
    }
    if (target != 0 && target->IsEnemy() && SetConfig::instance_->GetBattleUI().mDrawEnemyPopup == 0) {
        return;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        return;
    }
    bool isHeal = false;
    if (target != 0 && target->IsEnemy() && type == TYPE_HEAL) {
        GameUI::Order()->AddEnemyHeal(target, atn::atoi(text));
        isHeal = true;
    }

    PopupText param;
    param.mType = type;
    param.mText = text;
    param.mPosition = position;
    param.mScreenOfs = atn::constant::VEC3_ZERO;
    param.mValue = value;
    param.mFlags = flags;
    param.mSizeType = sizeType;
    param.mAttacker = attacker;
    param.mTarget = target;
    param.mElement = element;
    param.mElementColor = elementColor;
    param.mEndFrame = 30.0f;
    param.mDelayFrame = 0.0f;
    param.mIsShortened = 0;
    if (!isHeal) {
        switch (type) {
        case TYPE_DAMAGE:
            param.mEndFrame = 30.0f;
            if (target != 0 && (target->IsPlayer() || target->IsFriend())) {
                if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED ||
                    (flags & AttackInfo::FLAG_SHIELD) == AttackInfo::FLAG_SHIELD) {
                    param.mDamage = GetLayout(mDamage[DAMAGE_MY_GUARD]);
                } else {
                    param.mDamage = GetLayout(mDamage[DAMAGE_MY]);
                }
            } else if (element >= 0) {
                switch (element) {
                case db::SkillBase::ELEMENT_FIRE:
                    param.mDamage = GetLayout(mDamage[DAMAGE_FIRE]);
                    break;
                case db::SkillBase::ELEMENT_ICE:
                    param.mDamage = GetLayout(mDamage[DAMAGE_ICE]);
                    break;
                case db::SkillBase::ELEMENT_FOREST:
                    param.mDamage = GetLayout(mDamage[DAMAGE_FOREST]);
                    break;
                case db::SkillBase::ELEMENT_HOLY:
                    param.mDamage = GetLayout(mDamage[DAMAGE_HOLY]);
                    break;
                case db::SkillBase::ELEMENT_STAR:
                    param.mDamage = GetLayout(mDamage[DAMAGE_STAR]);
                    break;
                case db::SkillBase::ELEMENT_DARK:
                    param.mDamage = GetLayout(mDamage[DAMAGE_DARK]);
                    break;
                }
            } else {
                if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED ||
                    (flags & AttackInfo::FLAG_SHIELD) == AttackInfo::FLAG_SHIELD) {
                    param.mDamage = GetLayout(mDamage[DAMAGE_GUARD]);
                } else {
                    param.mDamage = GetLayout(mDamage[DAMAGE_NORMAL]);
                }
            }
            break;
        case TYPE_HEAL:
            param.mEndFrame = 30.0f;
            param.mDamage = GetLayout(mDamage[DAMAGE_HEAL]);
            break;
        case TYPE_EXP:
            param.mExp = GetLayout(mExp[value]);
            if (param.mExp != 0) {
                param.mEndFrame = param.mExp->mTask->GetLastFrame();
            }
            break;
        case TYPE_CONDITION:
        case TYPE_SLIP:
            param.mEndFrame = 30.0f;
            break;
        case TYPE_BOOST:
            param.mBoost = GetBoostLayout();
            if (param.mBoost != 0) {
                param.mEndFrame = param.mBoost->mTask->GetLastFrame();
            }
            break;
        case TYPE_POWERED:
            param.mBoost = GetLayout(mPowered);
            if (param.mBoost != 0) {
                param.mEndFrame = param.mBoost->mTask->GetLastFrame();
            }
            break;
        case TYPE_SCORE: {
            param.mEndFrame = 45.0f;
            wchar_t buffer[256];
            atn::swprintf(buffer, L"%+d", value);
            param.mText = buffer;
            break;
        }
        }
        if (attacker != 0 && combo > 1 && !attacker->GetHitIndex()) {
            param.mCombo = TakeComboLayout(target, combo);
            if (param.mCombo != 0) {
                param.mComboNum = combo;
                param.mEndFrame = param.mCombo->mTask->GetLastFrame();
                atn::SoundHandle sound = atn::SE::Play("SE_UICOM_023", 1.3f, 0, -1);
                float pitch = GetComboPitch(combo);
                sound.SetPitch(pitch, 0);
            }
        }
        if ((flags & AttackInfo::FLAG_STOLEN) == AttackInfo::FLAG_STOLEN) {
            param.mSkill = GetSkillLayout(SKILL_STEAL, attacker, target);
        } else if ((flags & AttackInfo::FLAG_WEAPON_SP) == AttackInfo::FLAG_WEAPON_SP) {
            param.mSkill = GetSkillLayout(SKILL_WEAPON, attacker, target);
        }
        if ((flags & AttackInfo::FLAG_HEAD_SHOT) == AttackInfo::FLAG_HEAD_SHOT) {
            param.mHeadshot = GetSkillLayout(SKILL_HEADSHOT, attacker, target);
        }
        if ((flags & AttackInfo::FLAG_CRITICAL) == AttackInfo::FLAG_CRITICAL) {
            param.mCritical = GetCriticalLayout(attacker, target);
        }
        if (target != 0 && target->IsEnemy() && Config::instance_->mIsDemo == 0 &&
            elementColor >= 0) {
            param.mElementHit = GetLayout(mElement);
        }
    }
    PushPopup(param);
}

PopupTask::Layout* PopupTask::GetSkillLayout(int no, const CharaTask* attacker, const CharaTask* target) {
    if (mSkill[no].mTask == 0) {
        return 0;
    }
    for (unsigned int i = 0; i < mPopups.size(); i++) {
        if (mPopups[i].mSkill == &mSkill[no] && mPopups[i].mAttacker == attacker && mPopups[i].mTarget == target) {
            mPopups[i].mSkill = 0;
        }
        if (mPopups[i].mHeadshot == &mSkill[no] && mPopups[i].mAttacker == attacker && mPopups[i].mTarget == target) {
            mPopups[i].mHeadshot = 0;
        }
    }
    return &mSkill[no];
}

PopupTask::Layout* PopupTask::GetCriticalLayout(const CharaTask* attacker, const CharaTask* target) {
    if (mCritical.mTask == 0) {
        return 0;
    }
    for (unsigned int i = 0; i < mPopups.size(); i++) {
        if (mPopups[i].mCritical == &mCritical && mPopups[i].mAttacker == attacker && mPopups[i].mTarget == target) {
            mPopups[i].mCritical = 0;
        }
    }
    return &mCritical;
}

PopupTask::Layout* PopupTask::GetBoostLayout() {
    if (mBoost.mTask == 0) {
        return 0;
    }
    for (unsigned int i = 0; i < mPopups.size(); i++) {
        if (mPopups[i].mBoost == &mBoost) {
            mPopups[i].mBoost = 0;
        }
    }
    return &mBoost;
}

// 0x8054E100
void PopupTask::PushPopup(PopupText& param) {
    if (mPopups.full()) {
        return;
    }
    if (param.mTarget != 0 &&
        (param.mTarget->IsPlayer() || param.mTarget->IsFriend()) &&
        SetConfig::GetInstance()->mBattleUI.mDrawFriendPopup == 0) {
        return;
    }
    if (param.mTarget != 0 && param.mTarget->IsEnemy() &&
        SetConfig::GetInstance()->mBattleUI.mDrawEnemyPopup == 0) {
        return;
    }
    float angle = 0.0f;
    for (unsigned int i = 0; i < mPopups.size(); i++) {
        if (mPopups[i].mFrame == 0 && (mPopups[i].mPosition - param.mPosition).GetLength() < 1.0f) {
            if (mPopups[i].mTarget != 0 &&
                (mPopups[i].mTarget->IsPlayer() ||
                 mPopups[i].mTarget->IsFriend())) {
                float frames = 1.0f;
                param.mDelayFrame += frames;
                param.mEndFrame += frames;
                mPopups[i].mIsShortened = 1;
                mPopups[i].mDamage = GetLayout(mDamage[DAMAGE_MY_GUARD]);
            } else {
                float frames = 8.0f;
                param.mDelayFrame += frames;
                param.mEndFrame += frames;
            }
            float step = 0.5f * (float)M_PI;
            atn::Vector3 offset(-20.0f, 0.0f, 0.0f);
            offset.Transform(atn::RotMatrixZ(angle + step * RANDOM_RATE()));
            angle += step;
            param.mScreenOfs = offset;
        }
    }
    mPopups.push_back(param);
}

// 0x8054E520
void PopupTask::ClearTexts() { mPopups.clear(); }

// 0x8054E52C
PopupTask::Layout* PopupTask::TakeComboLayout(const CharaTask* target, int combo) {
    for (unsigned int i = 0; i < mPopups.size(); i++) {
        if (mPopups[i].mCombo == &mCombo && mPopups[i].mTarget == target) {
            mPopups[i].mCombo = 0;
        }
    }
    return &mCombo;
}
