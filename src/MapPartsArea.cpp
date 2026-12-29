#include "MapPartsArea.h"

#include "AreaEffConfig.h"
#include "Config.h"
#include "EnemyManager.h"
#include "MapPartsRain.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "TownTask.h"
#include "atn/Crc.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"

#include <stdio.h>
#include <string.h>

inline MapPartsArea::MapPartsArea(atn::Task* parent, int type, const char* name)
    : MapPartsBase(parent, type), mIsRead(0), mNameCrc(atn::crc32(name)) {
    mFile.LoadRequest(name);
}

MapPartsArea* MapPartsArea::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    return SetTask(parent, type, csv.GetNextCell());
}

MapPartsArea* MapPartsArea::SetTask(atn::Task* parent, int type, const char* name) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsArea(parent, type, name);
    }
    return 0;
}

// Takes the scene away from the characters that use it. The name is descriptive.
template <typename Manager>
inline void RemoveScene(Manager* manager, atn::Scene* scene) {
    if (manager != 0) {
        for (typename Manager::Chara* chara = manager->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
            if (chara->GetModel()->GetScene() == scene) {
                chara->GetModel()->mScene = 0;
            }
        }
    }
}

MapPartsArea::~MapPartsArea() {
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        if (TownTask::instance_ != 0) {
            RemoveScene(PlayerManager::instance_, &mAreas[i]->mScene);
            RemoveScene(EnemyManager::instance_, &mAreas[i]->mScene);
            RemoveScene(NpcManager::instance_, &mAreas[i]->mScene);
        }
        delete mAreas[i];
    }
}

bool MapPartsArea::Query() {
    if (mIsRead != 0) {
        int isLoaded = 1;
        for (int i = 0; i < mAreas.size(); i++) {
            if (mAreas[i]->mScene.IsLoading()) {
                isLoaded = 0;
            }
        }
        if (isLoaded != 0 && IsChildTaskAllQueried()) {
            return true;
        }
    } else if (!mFile.IsLoading()) {
        ParseFile();
        mFile.Release();
        mIsRead = 1;
    }
    return false;
}

void MapPartsArea::ParseScene(atn::Scene* scene, atn::CsvTab& csv) {
    const char* word = csv.GetCurrentCell();
    if (strcmp(word, "AMBIENT_COLOR") == 0) {
        scene->GetAmbientLight().r = atn::atof(csv.GetNextCell());
        scene->GetAmbientLight().g = atn::atof(csv.GetNextCell());
        scene->GetAmbientLight().b = atn::atof(csv.GetNextCell());
        scene->GetAmbientLight().a = atn::atof(csv.GetNextCell());
    } else if (strcmp(word, "COVERAGEMAP") == 0) {
        atn::Vector2 center;
        atn::Vector2 size;
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "AREA") != 0) {
            atn::Vector2 min;
            atn::Vector2 max;
            min.x = atn::atof(cell);
            min.y = atn::atof(csv.GetNextCell());
            max.x = atn::atof(csv.GetNextCell());
            max.y = atn::atof(csv.GetNextCell());
            center = (min + max) * 0.5f;
            size = max - min;
        }
        const char* texture = csv.GetNextCell();
        std::string name(texture);
        if (atn::FileGetExtension(name) == "") {
            name += ".texture";
        }
        scene->SetCoverageTexture(center, size, name.c_str());
    } else if (strcmp(word, "CLOUDMAP") == 0) {
        atn::Vector2 speed(0.5f, 0.5f);
        atn::Vector3 position(0.0f, 0.0f, 0.0f);
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "USEMAP") == 0) {
            scene->SetCloudMap(atn::RenderManager::instance_->GetMainScene()->GetCloudMap());
        } else if (strcmp(cell, "DISABLE") != 0) {
            scene->mCloudsEnabled = 1;
            float width = atn::atof(cell);
            float height = atn::atof(csv.GetNextCell());
            char texture[0x100];
            strcpy(texture, csv.GetNextCell());
            const char* option = csv.GetNextCell();
            while (strcmp(option, "") != 0) {
                if (strcmp(option, "BACKGROUND") == 0) {
                    scene->mCloudTargets = 2;
                } else if (strcmp(option, "BACKGROUND_CHARACTER") == 0) {
                    scene->mCloudTargets = 3;
                } else if (strcmp(option, "CHARACTER") == 0) {
                    scene->mCloudTargets = 1;
                } else if (strcmp(option, "MUL") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_MUL;
                } else if (strcmp(option, "MUL2") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_MUL2;
                } else if (strcmp(option, "MUL4") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_MUL4;
                } else if (strcmp(option, "ADD") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_ADD;
                } else if (strcmp(option, "ADDBIAS") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_ADDBIAS;
                } else if (strcmp(option, "SUB") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_SUB;
                } else if (strcmp(option, "SUBBIAS") == 0) {
                    scene->GetCloudMap()->mBlendMode = atn::CoverageMap::BLEND_SUBBIAS;
                } else if (strcmp(option, "DIRECTION") == 0) {
                    float x = atn::atof(csv.GetNextCell());
                    float y = atn::atof(csv.GetNextCell());
                    float z = atn::atof(csv.GetNextCell());
                    if (atn::Vector3(x, y, z).GetSquareLength() > 0.0001f) {
                        scene->GetCloudMap()->mDirection = atn::Vector3(x, y, z).GetNormalize();
                    } else {
                        scene->GetCloudMap()->mDirection = atn::Vector3(0.0f, 0.0f, 0.0f);
                    }
                } else if (strcmp(option, "SPEED") == 0) {
                    float x = atn::atof(csv.GetNextCell());
                    float y = atn::atof(csv.GetNextCell());
                    speed = atn::Vector2(x, y);
                } else if (strcmp(option, "ROT") == 0) {
                    scene->GetCloudMap()->mAngle = atn::atof(csv.GetNextCell());
                    scene->GetCloudMap()->mAngleSpeed = atn::atof(csv.GetNextCell());
                } else if (strcmp(option, "POSITION") == 0) {
                    position.x = atn::atof(csv.GetNextCell());
                    position.y = atn::atof(csv.GetNextCell());
                    position.z = atn::atof(csv.GetNextCell());
                } else if (strcmp(option, "ANIMATION") == 0) {
                    int count = atn::atoi(csv.GetNextCell());
                    int time = atn::atoi(csv.GetNextCell());
                    scene->CreateCloudTextures(count);
                    scene->GetCloudMap()->mFrameRate = time;
                    for (int i = 0; i < count; i++) {
                        const char* name = csv.GetNextCell();
                        scene->GetCloudMap()->mTextures[i].LoadRequest(name);
                    }
                }
                option = csv.GetNextCell();
            }
            if (scene->GetCloudMap() != 0) {
                if (scene->GetCloudMap()->mTextures.size() == 0) {
                    scene->SetCloudTexture(texture);
                }
                scene->GetCloudMap()->mCenter = atn::Vector2(0.0f, 0.0f);
                scene->GetCloudMap()->mSize = atn::Vector2(width, height);
                scene->GetCloudMap()->mSpeed = speed;
                scene->GetCloudMap()->mOffset = position;
            }
        }
    } else if (strcmp(word, "FOG") == 0) {
        int isEnabled = strcmp(csv.GetNextCell(), "ON") == 0;
        if (isEnabled) {
            int mode = atn::atoi(csv.GetNextCell());
            float start = atn::atof(csv.GetNextCell());
            float end = atn::atof(csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            scene->GetFog().mMode = mode;
            scene->GetFog().mStart = start;
            scene->GetFog().mEnd = end;
            scene->GetFog().mColor = atn::Color(r, g, b, 1.0f);
        } else {
            scene->GetFog().mMode = atn::FogSettings::MODE_NONE;
        }
    } else if (strcmp(word, "LIGHT") == 0) {
        const char* type = csv.GetNextCell();
        if (strcmp(type, "POINT") == 0) {
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            float z = atn::atof(csv.GetNextCell());
            float radius = atn::atof(csv.GetNextCell());
            atn::Light light;
            light.SetPoint(atn::Vector3(x, y, z), radius, atn::Color(r, g, b, a));
            scene->AddLight(light);
        } else if (strcmp(type, "SPOT") == 0) {
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            float z = atn::atof(csv.GetNextCell());
            float directionX = atn::atof(csv.GetNextCell());
            float directionY = atn::atof(csv.GetNextCell());
            float directionZ = atn::atof(csv.GetNextCell());
            float radius = atn::atof(csv.GetNextCell());
            float angle = atn::atof(csv.GetNextCell());
            atn::Light light;
            light.SetSpot(atn::Vector3(x, y, z), atn::Vector3(directionX, directionY, directionZ), radius, angle,
                          atn::Color(r, g, b, a));
            scene->AddLight(light);
        } else if (strcmp(type, "KEY") == 0) {
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            float z = atn::atof(csv.GetNextCell());
            atn::Vector3 direction(x, y, z);
            scene->GetLight(0)->SetDirection(direction);
            scene->GetLight(0)->SetColor(atn::Color(r, g, b, a));
        }
    } else if (strcmp(word, "LIGHTSURROUND") == 0) {
        scene->GetLightSurround().r = atn::atof(csv.GetNextCell());
        scene->GetLightSurround().g = atn::atof(csv.GetNextCell());
        scene->GetLightSurround().b = atn::atof(csv.GetNextCell());
        scene->GetLightSurround().a = atn::atof(csv.GetNextCell());
    } else if (strcmp(word, "REFLECT") == 0) {
        scene->SetReflect(1);
        atn::Plane2 plane;
        float x = atn::atof(csv.GetNextCell());
        float y = atn::atof(csv.GetNextCell());
        float z = atn::atof(csv.GetNextCell());
        plane.mNormal = atn::Vector3(x, y, z);
        plane.mDistance = atn::atof(csv.GetNextCell());
        if (strcmp(csv.GetNextCell(), "OFF") == 0) {
            scene->SetReflect(0);
        }
        scene->SetReflectPlane(plane);
    } else if (strcmp(word, "GODRAY") == 0) {
        atn::RenderConfig::GodRay godRay;
        godRay.ReadCsv(csv);
        godRay.mDebug = scene->GetGodRay().mDebug;
        scene->SetGodRay(godRay);
    } else if (strcmp(word, "COLOR_MATRIX") == 0) {
        atn::RenderConfig::ColorMatrix matrix;
        matrix.ReadCsv(csv);
        if (matrix.mEnabled != 0) {
            scene->SetColorMatrix(matrix);
        }
    } else if (strcmp(word, "RAIN") == 0) {
        atn::RenderConfig::Rain rain;
        rain.ReadCsv(csv);
        scene->SetRain(rain);
    } else if (strcmp(word, "HAZE") == 0) {
        atn::RenderConfig::Haze haze;
        haze.ReadCsv(csv);
        scene->SetHaze(haze);
    } else if (strcmp(word, "SHADOW") == 0) {
        atn::RenderConfig::ShadowParam shadow;
        shadow.ReadCsv(csv);
        scene->SetShadowParams(shadow);
    }
}

// Reads the four components of a color. The name is descriptive.
inline void ReadColor(atn::Color& color, atn::CsvTab& csv) {  // 0x804948F0
    color.r = atn::atof(csv.GetNextCell());
    color.g = atn::atof(csv.GetNextCell());
    color.b = atn::atof(csv.GetNextCell());
    color.a = atn::atof(csv.GetNextCell());
}

void MapPartsArea::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    MapArea* area = 0;
    do {
        const char* word = csv.GetNextCell();
        if (strcmp(word, "AMBIENT_COLOR") == 0 || strcmp(word, "COVERAGEMAP") == 0 || strcmp(word, "CLOUDMAP") == 0 ||
            strcmp(word, "FOG") == 0 || strcmp(word, "RAIN") == 0 || strcmp(word, "HAZE") == 0 ||
            strcmp(word, "LIGHT") == 0 || strcmp(word, "LIGHTSURROUND") == 0 || strcmp(word, "GODRAY") == 0 ||
            strcmp(word, "COLOR_MATRIX") == 0 || strcmp(word, "SHADOW") == 0 || strcmp(word, "REFLECT") == 0) {
            ParseScene(&area->mScene, csv);
        } else if (strcmp(word, "AREA") == 0) {
            MapArea* newArea = new (MEMORY_TAG_12, "", "", 0) MapArea;
            MapArea& data = *newArea;
            strncpy(data.mName, csv.GetNextCell(), sizeof(data.mName));
            data.mName[sizeof(data.mName) - 1] = '\0';
            data.mNameCrc = atn::crc32(data.mName);
            atn::AABB box;
            box.mMin.x = atn::atof(csv.GetNextCell());
            box.mMin.y = atn::atof(csv.GetNextCell());
            box.mMin.z = atn::atof(csv.GetNextCell());
            box.mMax.x = atn::atof(csv.GetNextCell());
            box.mMax.y = atn::atof(csv.GetNextCell());
            box.mMax.z = atn::atof(csv.GetNextCell());
            data.mBoxes.push_back(box);
            data.mScene.GetFog() = atn::RenderManager::Order()->GetScene()->GetFog();
            data.mScene.GetAmbientLight() = atn::RenderManager::Order()->GetScene()->GetAmbientLight();
            data.mScene.AddLight(*atn::RenderManager::Order()->GetKeyLight());
            data.mEffConfig = 0;
            data.mRain = 0;
            mAreas.push_back(newArea);
            area = newArea;
        } else if (strcmp(word, "AREA_BOX") == 0) {
            atn::AABB box;
            box.mMin.x = atn::atof(csv.GetNextCell());
            box.mMin.y = atn::atof(csv.GetNextCell());
            box.mMin.z = atn::atof(csv.GetNextCell());
            box.mMax.x = atn::atof(csv.GetNextCell());
            box.mMax.y = atn::atof(csv.GetNextCell());
            box.mMax.z = atn::atof(csv.GetNextCell());
            area->mBoxes.push_back(box);
        } else if (strcmp(word, "AREA_CYLINDER") == 0) {
            atn::Cylinder cylinder;
            cylinder.mPosition.x = atn::atof(csv.GetNextCell());
            cylinder.mPosition.y = atn::atof(csv.GetNextCell());
            cylinder.mPosition.z = atn::atof(csv.GetNextCell());
            cylinder.mHeight = atn::atof(csv.GetNextCell());
            cylinder.mRadius = atn::atof(csv.GetNextCell());
            area->mCylinders.push_back(cylinder);
        } else if (strcmp(word, "EFF_CONFIG") == 0) {
            if (area != 0) {
                area->mEffConfig = AreaEffConfig::SetTask(this, csv.GetNextCell());
            }
        } else if (strcmp(word, "SET_AREA") == 0) {
            if (area != 0) {
                area->mNames.push_back(atn::FileGetNameWithoutExtension(atn::FileGetLeaf(csv.GetNextCell())));
            }
        } else if (strcmp(word, "RAINDROPS") == 0) {
            if (area != 0) {
                area->mRain = MapPartsRain::SetTask(this, 8, csv);
                area->mRain->CreateDrops();
                area->mRain->SetTaskPause(1);
            }
        } else if (strcmp(word, "MODEL") == 0) {
        } else if (strcmp(word, "MODEL_MAT_COLOR") == 0) {
            if (area != 0) {
                MapArea::MatColorInfo color;
                color.mNameCrc =
                    atn::crc32(atn::FileGetNameWithoutExtension(atn::FileGetLeaf(csv.GetNextCell())).c_str());
                ReadColor(color.mColor, csv);
                area->mMatColors.push_back(color);
            }
        }
    } while (csv.NextLine());
}

void MapPartsArea::SetMindows(atn::MindowsFolder* folder) {
    for (int i = 0; i < mAreas.size(); i++) {
        atn::MindowsFolder* areaFolder = folder->AddFolder(mAreas[i]->mName);
        areaFolder->AddFloat("Ambient R", &mAreas[i]->mScene.GetAmbientLight().r, 0.0f, 1.0f, 0.01f, 0, 0);
        areaFolder->AddFloat("Ambient G", &mAreas[i]->mScene.GetAmbientLight().g, 0.0f, 1.0f, 0.01f, 0, 0);
        areaFolder->AddFloat("Ambient B", &mAreas[i]->mScene.GetAmbientLight().b, 0.0f, 1.0f, 0.01f, 0, 0);
        areaFolder->AddFloat("LS R", &mAreas[i]->mScene.GetLightSurround().r, 0.0f, 1.0f, 0.01f, 0, 0);
        areaFolder->AddFloat("LS G", &mAreas[i]->mScene.GetLightSurround().g, 0.0f, 1.0f, 0.01f, 0, 0);
        areaFolder->AddFloat("LS B", &mAreas[i]->mScene.GetLightSurround().b, 0.0f, 1.0f, 0.01f, 0, 0);

        atn::MindowsFolder* fogFolder = areaFolder->AddFolder("Fog");
        fogFolder->AddInt("Fog Mode", &mAreas[i]->mScene.GetFog().mMode, 0, 6, 1, 0, 0);
        fogFolder->AddFloat("Fog Start", &mAreas[i]->mScene.GetFog().mStart, 0.0f, 10000.0f, 1.0f, 0, 0);
        fogFolder->AddFloat("Fog End", &mAreas[i]->mScene.GetFog().mEnd, 0.0f, 10000.0f, 1.0f, 0, 0);
        fogFolder->AddFloat("Fog R", &mAreas[i]->mScene.GetFog().mColor.r, 0.0f, 1.0f, 0.01f, 0, 0);
        fogFolder->AddFloat("Fog G", &mAreas[i]->mScene.GetFog().mColor.g, 0.0f, 1.0f, 0.01f, 0, 0);
        fogFolder->AddFloat("Fog B", &mAreas[i]->mScene.GetFog().mColor.b, 0.0f, 1.0f, 0.01f, 0, 0);

        if (mAreas[i]->mScene.mHasGodRay != 0) {
            atn::MindowsFolder* child = areaFolder->AddFolder("GodRay");
            mAreas[i]->mScene.GetGodRay().AddParams(child);
        }
        if (mAreas[i]->mScene.mHasColorMatrix != 0) {
            atn::MindowsFolder* child = areaFolder->AddFolder("ColorMatrix");
            mAreas[i]->mScene.GetColorMatrix().AddParams(child);
        }
        if (mAreas[i]->mScene.mHasRain != 0) {
            mAreas[i]->mScene.GetRain().AddParams(areaFolder->AddFolder("Rain"));
        }
        if (mAreas[i]->mRain != 0) {
            mAreas[i]->mRain->SetMindows(areaFolder);
        }
        if (mAreas[i]->mScene.mHasHaze != 0) {
            mAreas[i]->mScene.GetHaze().AddParams(areaFolder->AddFolder("Haze"));
        }
        if (mAreas[i]->mScene.mHasShadow != 0) {
            char name[0x100];
            strcpy(name, "Shadows");
            atn::MindowsFolder* child = areaFolder->AddFolder(name);
            mAreas[i]->mScene.GetShadow().AddParams(child);
        }
        if (mAreas[i]->mScene.GetCoverageMap() != 0) {
            atn::CoverageMap* coverage = mAreas[i]->mScene.GetCoverageMap();
            char name[0x100];
            strcpy(name, "Coverage");
            atn::MindowsFolder* child = areaFolder->AddFolder(name);
            child->AddFloat("Size X", &coverage->mSize.x, 1.0f, 10000.0f, 1.0f, 0, 0);
            child->AddFloat("Size Y", &coverage->mSize.y, 1.0f, 10000.0f, 1.0f, 0, 0);
            child->AddFloat("Center X", &coverage->mCenter.x, -100000.0f, 100000.0f, 1.0f, 0, 0);
            child->AddFloat("Center Y", &coverage->mCenter.y, -100000.0f, 100000.0f, 1.0f, 0, 0);
        }
        if (mAreas[i]->mScene.GetCloudMap() != 0 && mAreas[i]->mScene.mCloudMapOverride == 0) {
            atn::MindowsFolder* child = areaFolder->AddFolder("Clouds");
            atn::CoverageMap* clouds = mAreas[i]->mScene.GetCloudMap();
            child->AddFloat("Size X", &clouds->mSize.x, 1.0f, 10000.0f, 1.0f, 0, 0);
            child->AddFloat("Size Y", &clouds->mSize.y, 1.0f, 10000.0f, 1.0f, 0, 0);
            child->AddFloat("Speed X", &clouds->mSpeed.x, -10000.0f, 10000.0f, 1.0f, 0, 0);
            child->AddFloat("Speed  Y", &clouds->mSpeed.y, -10000.0f, 10000.0f, 1.0f, 0, 0);
            child->AddVector3("Direction", &clouds->mDirection, -10000.0f, 10000.0f, 0.01f, 0, 0);
            child->AddInt("BlendMode", &clouds->mBlendMode, 0, 6, 1, 0, 0);
            child->AddInt("Frame Rate", &clouds->mFrameRate, 0, 1000, 1, 0, 0);
        }
        for (unsigned int j = 0; j < mAreas[i]->mBoxes.size(); j++) {
            atn::AABB& box = mAreas[i]->mBoxes[j];
            areaFolder->AddVector3("Box Min", &box.mMin, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
            areaFolder->AddVector3("Box Max", &box.mMax, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
        }
        for (int j = 0; j < mAreas[i]->mScene.GetLightNum(); j++) {
            char name[0x100];
            sprintf(name, "Light %d", j);
            atn::MindowsFolder* child = areaFolder->AddFolder(name);
            mAreas[i]->mScene.GetLight(j)->AddMindows(child);
        }
        mAreas[i]->mScene.AddReflectMindows(areaFolder);
    }
}

void MapPartsArea::Execute() {
    for (int i = 0; i < mAreas.size(); i++) {
        atn::Scene& scene = mAreas[i]->mScene;
        atn::Vector2 speed = atn::RenderConfig::instance_->GetCloudSpeed();  // not used, but the game reads it
        if (scene.GetCloudMap() != 0 && scene.mCloudMapOverride == 0) {
            scene.GetCloudMap()->Update();
        }
    }
}

void MapPartsArea::Draw() {
    if (Config::instance_->mDrawMapBounds != 0) {
        MapArea* area;
        for (int i = 0; i < mAreas.size(); i++) {
            area = mAreas[i];
            unsigned int j = 0;
            if (!area->mBoxes.empty()) {
                for (; j < area->mBoxes.size(); j++) {
                    area->mBoxes[j].DrawEdges(area->mScene.mAmbient.ToArgb());
                }
            }
            for (j = 0; j < area->mCylinders.size(); j++) {
                const atn::Cylinder& cylinder = area->mCylinders[j];
                atn::DrawHelper::instance_->DrawCylinder(cylinder.mPosition.x, cylinder.mPosition.y,
                                                         cylinder.mPosition.z, 0.0f, cylinder.mRadius,
                                                         cylinder.mHeight, 16, 0xFFFFFFFF);
            }
            area->mScene.DrawLights();
        }
    }
}

atn::AABB MapPartsArea::MakeBox(atn::AABBTree* tree) {
    atn::AABB box;
    box.mMin = atn::Vector3(1e16f, 1e16f, 1e16f);
    box.mMax = atn::Vector3(-1e16f, -1e16f, -1e16f);
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        MapArea* area = mAreas[i];
        for (unsigned int j = 0; j < area->mBoxes.size(); j++) {
            box = area->mBoxes[j].GetUnion(box);
        }
    }
    return box;
}

MapArea* MapPartsArea::FindArea(const atn::Sphere& sphere) {
    for (std::vector<MapArea*>::iterator it = mAreas.begin(); it != mAreas.end(); ++it) {
        for (unsigned int i = 0; i < (*it)->mBoxes.size(); i++) {
            if ((*it)->mBoxes[i].IsCenterInside(sphere)) {
                return *it;
            }
        }
        for (unsigned int i = 0; i < (*it)->mCylinders.size(); i++) {
            if ((*it)->mCylinders[i].IsTouching(sphere)) {
                return *it;
            }
        }
    }
    return 0;
}
