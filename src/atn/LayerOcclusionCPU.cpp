#include "atn/LayerOcclusionCPU.h"

#include "atn/Camera.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRender.h"
#include "atn/MathUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/MemoryManager.h"
#include "atn/ModelBase.h"
#include "atn/ModelChunk.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/MathConstant.h"

#include <algorithm>
#include <math.h>
#include <nw4r/math.h>
#include <revolution/GX.h>
#include <revolution/OS.h>
#include <types.h>

namespace atn {

// The last points that were projected and their indices, the slot is the index modulo 16. The names are descriptive.
static Vector3 sCachedPoints[16];
static unsigned short sCachedIndices[16];

// Draws the edges of a triangle; inlined twice in 0x800B47AC and its own copy is removed by the linker. It is the
// first function of the file: its constants (0.5, 255 and 0 at 0x80880F40) come before those of the constructor, and
// the scheduling of 0x800B3978 shows that a function was compiled before it. The name is descriptive.
void DrawTriangle(const Vector3& point0, const Vector3& point1, const Vector3& point2, const Color& color) {
    DrawHelper::instance_->DrawLine(point0, point1, 0.0f, color.ToArgb());
    DrawHelper::instance_->DrawLine(point1, point2, 0.0f, color.ToArgb());
    DrawHelper::instance_->DrawLine(point2, point0, 0.0f, color.ToArgb());
}

// Makes a depth map of half the size: the smallest depth of four cells. The name is descriptive.
static void HalveDepth(float* destination, const float* source, int width, int height) {  // 0x800B3978
    int halfWidth = width / 2;
    int halfHeight = height / 2;
    for (int y = 0; y < halfHeight; y++) {
        float* row = &destination[y * halfWidth];
        for (int x = 0; x < halfWidth; x++) {
            float depth00 = source[y * 2 * width + x * 2];
            float depth01 = source[y * 2 * width + x * 2 + 1];
            float depth10 = source[(y * 2 + 1) * width + x * 2];
            float depth11 = source[(y * 2 + 1) * width + x * 2 + 1];
            float depth = depth00;
            depth = std::min(depth, depth01);
            depth = std::min(depth, depth10);
            depth = std::min(depth, depth11);
            *row++ = depth;
        }
    }
}

LayerOcclusionCPU::LayerOcclusionCPU() : IRenderLayer("OcclusionCPU", -1, -1), mHasOccluder(0) {
    for (int i = 0; i < 5; i++) {
        int count = 32 >> i;
        count *= count;
        mDepth[i] = new (0x20, MEMORY_TAG_6, "", "", 0) float[count];
        for (int j = 0; j < count; j++) {
            mDepth[i][j] = 1.0f;
        }
    }
}

LayerOcclusionCPU::~LayerOcclusionCPU() {
    for (int i = 0; i < 5; i++) {
        delete[] mDepth[i];
    }
}

void LayerOcclusionCPU::Render(RenderCommand* list) {
    for (RenderCommand* command = list; command != 0; command = command->mNext) {
        if (command->mRender->GetRenderType() == 0) {
            const OccluderChunk* chunk;
            const OccluderTree* tree;
            ModelBase* model = static_cast<ModelBase*>(command->mRender);
            chunk = model->mLod[0].mHandle.GetOccluder();
            tree = model->mLod[0].mHandle.GetOccluderTree();
            if (chunk != 0) {
                DrawChunk(model, chunk);
            } else if (tree != 0) {
                DrawTree(tree, &RenderManager::instance_->GetCamera().GetFrustum(), 0);
            }
            mHasOccluder = 1;
        }
    }
}

void LayerOcclusionCPU::Prepare(RenderCommand* list) {
    if (list == 0) {
        for (int i = 0; i < 5; i++) {
            int count = 32 >> i;
            count *= count;
            for (int j = 0; j < count; j++) {
                mDepth[i][j] = 1.0f;
            }
        }
    }
}

void LayerOcclusionCPU::Begin() {
    float* map = mDepth[0];
    for (int i = 0; i < 32 * 32; i++) {
        map[i] = 1.0f;
    }
    GraphicsDevice::instance_->SetViewport(0, 0, 32, 32);
    mHasOccluder = 0;
}

void LayerOcclusionCPU::End() {
    for (int i = 0; i < 4; i++) {
        HalveDepth(mDepth[i + 1], mDepth[i], 32 >> i, 32 >> i);
    }
    GraphicsDevice::instance_->ResetViewport();

    if (RenderConfig::instance_->mOcclusionDebug != 0) {
        static bool isCreated = false;
        static unsigned char* pixels;
        static GXTexObj texture;
        if (!isCreated) {
            unsigned int size = GXGetTexBufferSize(32, 32, GX_TF_I8, GX_FALSE, 0);
            pixels = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
            GXInitTexObj(&texture, pixels, 32, 32, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
            GXInitTexObjLOD(&texture, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
            isCreated = true;
        }
        unsigned char* destination = pixels;
        const float* map = mDepth[0];
        for (int y = 0; y < 32; y++) {
            unsigned char* row = &destination[y * 32];
            for (int x = 0; x < 32; x++) {
                float depth = map[y * 32 + x];
                int brightness = 255.0f * depth;
                if (1.0f == depth) {
                    brightness = 0;
                }
                *row++ = brightness;
            }
        }
        EncodeTexture(pixels, GX_TF_I8, 32, 32);
        DrawHelper::instance_->DrawD2(16.0f, 32.0f, 0.0f, 128.0f, 128.0f, 0xFFFFFFFF, &texture, false);
    }
}

// Zero to compare with and one, a pair for psq_l (0x807790A8). The name is descriptive.
static float sZeroOne[2] = {0.0f, 1.0f};

// Cuts off the part of a convex polygon that is on the outer side of the plane; numOut gets the number of the points
// that are left. The name is descriptive. An asm function: it calculates with paired singles, keeps the results of two
// compares in cr0 and cr1 and moves one to the other (mcrf), which no C++ makes.
asm static void ClipPolygon(register const Plane2& plane, register const Vector3* points, register int count,
                            register Vector3* out, register int* numOut) {
    nofralloc
    stwu r1, -0x10(r1)
    mfcr r0
    lis r8, sZeroOne@ha
    stw r0, 0xC(r1)
    addi r8, r8, sZeroOne@l
    li r9, 0
    mtctr count
    subi count, count, 1
    psq_l f8, 0(r8), 0, 0
    psq_l f0, 0(plane), 0, 0
    psq_l f1, 8(plane), 0, 0
    ps_neg f0, f0
    ps_neg f1, f1
    psq_l f2, 0(points), 0, 0
    psq_l f3, 8(points), 1, 0
    addi r3, points, 12
    ps_mul f9, f2, f0
    ps_madd f10, f3, f1, f9
    ps_sum0 f6, f10, f10, f10
    ps_cmpo0 cr0, f8, f6
next:
    psq_l f4, 0(r3), 0, 0
    psq_l f5, 8(r3), 1, 0
    ps_mul f9, f4, f0
    ps_madd f10, f5, f1, f9
    ps_sum0 f7, f10, f10, f10
    ps_cmpo0 cr1, f8, f7
    addi r3, r3, 12
    blt lastInside
    blt cr1, cross
advance:
    ps_mr f2, f4
    ps_mr f3, f5
    ps_mr f6, f7
    mcrf cr0, cr1
    subi count, count, 1
    cmpwi cr2, count, 0
    bne cr2, test
    mr r3, points
test:
    bdnz next
    b done
lastInside:
    blt cr1, add
cross:
    fsub f10, f6, f7
    fres f9, f10
    fmul f6, f9, f6
    ps_sub f9, f4, f2
    ps_sub f10, f5, f3
    ps_madds0 f9, f9, f6, f2
    ps_madds0 f10, f10, f6, f3
    psq_st f9, 0(out), 0, 0
    stfs f10, 8(out)
    addi out, out, 12
    addi r9, r9, 1
    blt cr1, add
    b advance
add:
    addi r9, r9, 1
    psq_st f4, 0(out), 0, 0
    stfs f5, 8(out)
    addi out, out, 12
    b advance
done:
    stw r9, 0(numOut)
    lwz r12, 0xC(r1)
    mtcrf 0xFF, r12
    addi r1, r1, 0x10
    blr
}

void LayerOcclusionCPU::DrawTree(const OccluderTree* tree, const Frustum* frustum, int nodeNo) {
    const OccluderTree::Node* node = &tree->mNodes[nodeNo];
    int visible = frustum->TestBox(node->mBox);
    if (visible == 2) {
        DrawTriangles(&tree->mIndices[node->mStart * 3], node->mCount * 3,
                      tree->mFraction == -1 ? STREAM_FORMAT_F32 : STREAM_FORMAT_S16, tree->mFraction,
                      tree->mPositions, 0, 0);
    } else if (visible == 1) {
        DrawTriangles(&tree->mIndices[node->mOwnStart * 3], node->mOwnCount * 3,
                      tree->mFraction == -1 ? STREAM_FORMAT_F32 : STREAM_FORMAT_S16, tree->mFraction,
                      tree->mPositions, 1, 0);
        for (int i = 0; i < 4; i++) {
            if (node->mChildren[i] != -1) {
                DrawTree(tree, frustum, node->mChildren[i]);
            }
        }
    }
}

void LayerOcclusionCPU::DrawChunk(const ModelBase* model, const OccluderChunk* chunk) {
    for (int i = 0; i < chunk->mPartCount; i++) {
        const OccluderChunk::Part* part = chunk->mParts[i];
        Matrix3x4 matrix = *(part->mNodeNo < 0 ? 0 : &model->GetPose().mNodeMtx[part->mNodeNo]);
        bool isIdentity = matrix == constant::MTX34_IDENTITY;
        int count = part->mIndexCount;
        const unsigned short* indices = part->mIndices;
        const StreamChunk* stream = model->mLod[0].mChunk->mStreams[part->mMeshNo];
        const StreamAttribute* attribute = stream->mDescriptor->mAttributes;
        const unsigned char* positions = stream->mPositions;
        int type = attribute->mFormat;
        int fraction = attribute->mFraction;
        DrawTriangles(indices, count, type, fraction, positions, 1, isIdentity ? 0 : &matrix);
    }
}

// Reads a point of three fixed point numbers. The name is descriptive.
static inline void LoadPoint(Vector3& point, const short* source) {
    point.x = ReadScaledValue(&source[0]);
    point.y = ReadScaledValue(&source[1]);
    point.z = ReadScaledValue(&source[2]);
}

// Tells which side of a triangle the camera sees, negative for the back. The name is descriptive.
static inline float GetFacing(const Vector3& point0, const Vector3& point1, const Vector3& point2,
                              const Vector3& eye) {
    Vector3 view = point0 - eye;
    Vector3 edge1 = point1 - point0;
    Vector3 edge2 = point2 - point0;
    Vector3 normal = edge1.Cross(edge2);
    return normal.Dot(view);
}

void LayerOcclusionCPU::DrawTriangles(const unsigned short* indices, int count, int type, int fraction,
                                      const unsigned char* vertices, int isClipped, const Matrix3x4* matrix) {
    // Both polygons and the spans are in the locked cache.
    Vector3* points[2];
    points[0] = (Vector3*)0xE0000000;
    points[1] = (Vector3*)0xE00000C0;
    mSpans = (Span*)0xE0000180;
    OSSetGQR6(OS_GQR_TYPE_S16, fraction);
    for (int i = 0; i < 16; i++) {
        sCachedIndices[i] = 0xFFFF;
    }

    int triangleCount = count / 3;
    for (int i = 0; i < triangleCount; i++) {
        const unsigned short index0 = *indices++;
        const unsigned short index1 = *indices++;
        const unsigned short index2 = *indices++;
        Vector3 vertex0;
        Vector3 vertex1;
        Vector3 vertex2;
        if (type == STREAM_FORMAT_F32) {
            const Vector3* source = (const Vector3*)vertices;
            vertex0 = source[index0];
            vertex1 = source[index1];
            vertex2 = source[index2];
        } else if (type == STREAM_FORMAT_S16) {
            OSSetGQR6(OS_GQR_TYPE_S16, fraction);
            const short* source = (const short*)vertices;
            LoadPoint(vertex0, &source[index0 * 3]);
            LoadPoint(vertex1, &source[index1 * 3]);
            LoadPoint(vertex2, &source[index2 * 3]);
        }
        if (matrix != 0) {
            vertex0.Transform(*matrix);
            vertex1.Transform(*matrix);
            vertex2.Transform(*matrix);
        }

        const Camera& camera = RenderManager::instance_->GetCamera();
        if (GetFacing(vertex0, vertex1, vertex2, camera.GetPosition()) < 0.0f) {
            if (RenderConfig::instance_->mOcclusionDebugModel != 0) {
                DrawTriangle(vertex0, vertex1, vertex2, Color(0.0f, 1.0f, 0.0f, 1.0f));
            }
            continue;
        }

        points[0][0] = vertex0;
        points[0][1] = vertex1;
        points[0][2] = vertex2;
        if (RenderConfig::instance_->mOcclusionDebugModel != 0) {
            DrawTriangle(vertex0, vertex1, vertex2, Color(1.0f, 1.0f, 1.0f, 1.0f));
        }

        int pointCount = 3;
        if (isClipped != 0) {
            for (int j = 0; j < 6 && pointCount >= 3; j++) {
                int num = 0;
                ClipPolygon(camera.GetFrustum().mWorldPlanes[j], points[j % 2], pointCount, points[(j + 1) % 2],
                            &num);
                pointCount = num;
            }
            if (pointCount < 3) {
                continue;
            }
            for (int j = 0; j < pointCount; j++) {
                Vector3 point = points[0][j];
                points[0][j] = RenderManager::instance_->GetScreenPosition(point);
            }
        } else {
            unsigned short slot0 = index0 % 16;
            unsigned short slot1 = index1 % 16;
            unsigned short slot2 = index2 % 16;
            if (sCachedIndices[slot0] == index0) {
                points[0][0] = sCachedPoints[slot0];
            } else {
                points[0][0] = RenderManager::instance_->GetScreenPosition(points[0][0]);
                sCachedIndices[slot0] = index0;
                sCachedPoints[slot0] = points[0][0];
            }
            if (sCachedIndices[slot1] == index1) {
                points[0][1] = sCachedPoints[slot1];
            } else {
                points[0][1] = RenderManager::instance_->GetScreenPosition(points[0][1]);
                sCachedIndices[slot1] = index1;
                sCachedPoints[slot1] = points[0][1];
            }
            if (sCachedIndices[slot2] == index2) {
                points[0][2] = sCachedPoints[slot2];
            } else {
                points[0][2] = RenderManager::instance_->GetScreenPosition(points[0][2]);
                sCachedIndices[slot2] = index2;
                sCachedPoints[slot2] = points[0][2];
            }
        }
        DrawPolygon(points[0], pointCount);
    }
}

void LayerOcclusionCPU::AddEdge(int x0, int y0, int x1, int y1, int isStart, int offset) {
    int width = x1 - x0;
    int height = y1 - y0;
    if (height == 0) {
        return;
    }
    float slope = (float)width / (float)height;
    int start = y0 + offset < 0 ? 0 : y0 + offset;
    int end = MIN(y1, 32);
    for (int y = start; y < end; y++) {
        if (y >= 0 && y < 32) {
            int x = x0 + (int)(slope * (float)(y - y0));
            if (isStart != 0) {
                mSpans[y].mStart = x;
            } else {
                mSpans[y].mEnd = x;
            }
        }
    }
}

// The larger one of two numbers. fsel is not made from C++; the difference and the result are in one register
// (0x800B55C4, 0x800B55CC) and the result is copied to its variable (0x800B55E0). The name is descriptive.
static inline float FastMax(register float a, register float b) {
    register float result;
    asm {
        fsubs result, a, b
        fsel result, result, a, b
    }
    return result;
}

// The steps are those of the well-known FillConvexPolygon in Michael Abrash's Graphics Programming Black Book, and
// AddEdge is like its ScanEdge. The order of the variables follows that listing and fits the registers.
void LayerOcclusionCPU::DrawPolygon(const Vector3* points, int count) {
    struct Cell {
        int x;
        int y;
    };

    int i, minIndexL, maxIndex, minIndexR;
    int minY, maxY, topIsFlat, leftEdgeDir;
    int height;
    int left, right;
    int nextIndex, previousIndex;

    Cell cells[16];
    cells[0].x = points[0].x;
    cells[0].y = points[0].y;
    int maxX = cells[0].x;
    int minX = cells[0].x;
    maxY = cells[0].y;
    minY = cells[0].y;
    float depth = points[0].z;
    minIndexR = 0;
    maxIndex = 0;
    for (i = 1; i < count; i++) {
        cells[i].x = points[i].x;
        cells[i].y = points[i].y;
        depth = FastMax(depth, points[i].z);
        minX = std::min(minX, cells[i].x);
        maxX = std::max(maxX, cells[i].x);
        if (cells[i].y < minY) {
            minY = cells[i].y;
            minIndexR = i;
        }
        if (cells[i].y > maxY) {
            maxY = cells[i].y;
            maxIndex = i;
        }
    }
    if (minY == maxY || minX == maxX) {
        return;
    }

    // The two ends of the upper edge, the same point if there is none.
    minIndexL = minIndexR;
    while (cells[minIndexR].y == minY) {
        minIndexR = (minIndexR + count + 1) % count;
    }
    right = (minIndexR + count - 1) % count;
    while (cells[minIndexL].y == minY) {
        minIndexL = (minIndexL + count - 1) % count;
    }
    left = (minIndexL + count + 1) % count;

    // The direction from the top to the bottom along the left side.
    leftEdgeDir = -1;
    topIsFlat = right != left;
    if (topIsFlat) {
        if (cells[left].x > cells[right].x) {
            int temp = left;
            left = right;
            right = temp;
            leftEdgeDir = 1;
        }
    } else {
        previousIndex = (left + count - 1) % count;
        nextIndex = (right + 1) % count;
        if ((cells[nextIndex].x - cells[left].x) * (cells[previousIndex].y - cells[left].y) -
                (cells[nextIndex].y - cells[left].y) * (cells[previousIndex].x - cells[left].x) <
            0) {
            int temp = left;
            left = right;
            right = temp;
            leftEdgeDir = 1;
        }
    }

    int lastLine = Clamp(maxY, 0, 31);
    int firstLine = Clamp(minY, 0, 31);
    int visibleHeight = lastLine - firstLine - 1 + topIsFlat;
    height = maxY - minY - 1 + topIsFlat;
    if (visibleHeight <= 0) {
        return;
    }

    int skipFirst = topIsFlat ? 0 : 1;
    do {
        previousIndex = left;
        left = (left + leftEdgeDir + count) % count;
        AddEdge(cells[previousIndex].x, cells[previousIndex].y, cells[left].x, cells[left].y, 1, skipFirst);
        skipFirst = 0;
    } while (left != maxIndex);

    int rightEdgeDir = -leftEdgeDir;
    skipFirst = topIsFlat ? 0 : 1;
    do {
        previousIndex = right;
        right = (right + rightEdgeDir + count) % count;
        AddEdge(cells[previousIndex].x - 1, cells[previousIndex].y, cells[right].x - 1, cells[right].y, 0,
                skipFirst);
        skipFirst = 0;
    } while (right != maxIndex);

    float* map = GetDepth(0);
    int start = minY + 1 - topIsFlat;
    for (int y = start; y < start + height; y++) {
        if (y >= 0 && y < 32) {
            const Span& span = mSpans[y];
            float* row = &map[y * 32];
            float* cell = &row[span.mStart];
            for (int x = span.mStart; x <= span.mEnd && x < 32; x++) {
                if (x >= 0 && *cell > depth) {
                    *cell = depth;
                }
                cell++;
            }
        }
    }
}

int LayerOcclusionCPU::IsHidden(const AABB& box) {
    if (mHasOccluder == 0) {
        return 0;
    }
    AABB view = box.GetTransformed(RenderManager::instance_->GetCamera().mViewMtx);
    if (view.mMin.z < -RenderManager::instance_->GetCamera().GetFarClip() ||
        view.mMax.z > -RenderManager::instance_->GetCamera().GetNearClip()) {
        if (RenderConfig::instance_->mOcclusionDebug != 0) {
            box.DrawEdges(0xFFFFFFFF);
        }
        return 0;
    }

    AABB screen = view.ProjectViewToScreen();
    float screenWidth = GraphicsDevice::instance_->GetWidth();
    float screenHeight = GraphicsDevice::instance_->GetHeight();
    screen.mMin.x = Clamp(screen.mMin.x, 0.0f, screenWidth);
    screen.mMin.y = Clamp(screen.mMin.y, 0.0f, screenHeight);
    screen.mMax.x = Clamp(screen.mMax.x, 0.0f, screenWidth);
    screen.mMax.y = Clamp(screen.mMax.y, 0.0f, screenHeight);
    float width = screen.mMax.x - screen.mMin.x;
    float height = screen.mMax.y - screen.mMin.y;
    float area = width * height;
    if (width < RenderConfig::instance_->mOcclusionModelArea && height < RenderConfig::instance_->mOcclusionModelArea &&
        area < RenderConfig::instance_->mOcclusionModelArea) {
        if (RenderConfig::instance_->mOcclusionDebug != 0) {
            DrawHelper::instance_->DrawD2LineRect(screen.mMin.x, screen.mMin.y, 0.0f, width, height, 0xFFFFFF00);
        }
        return 1;
    }

    float scaleX = 32.0f / (float)GraphicsDevice::instance_->GetWidth();
    float scaleY = 32.0f / (float)GraphicsDevice::instance_->GetHeight();
    int x0 = Clamp((int)floorf(screen.mMin.x * scaleX), 0, 31);
    int y0 = Clamp((int)floorf(screen.mMin.y * scaleY), 0, 31);
    int x1 = Clamp((int)ceilf(screen.mMax.x * scaleX), 0, 31);
    int y1 = Clamp((int)ceilf(screen.mMax.y * scaleY), 0, 31);
    if (x1 - x0 >= 31 || y1 - y0 >= 31) {
        if (RenderConfig::instance_->mOcclusionDebug3D != 0) {
            box.DrawEdges(0xFF0000FF);
        }
        return 0;
    }
    if (IsRectHidden(x0, y0, x1, y1, 4, screen.mMin.z)) {
        if (RenderConfig::instance_->mOcclusionDebug != 0) {
            DrawHelper::instance_->DrawD2LineRect(screen.mMin.x, screen.mMin.y, 0.0f, width, height, 0xFFFF0000);
        }
        if (RenderConfig::instance_->mOcclusionDebug3D != 0) {
            box.DrawEdges(0xFF00FFFF);
        }
        return 1;
    }
    if (RenderConfig::instance_->mOcclusionDebug != 0) {
        DrawHelper::instance_->DrawD2LineRect(screen.mMin.x, screen.mMin.y, 0.0f, width, height, 0xFF7F7F7F);
    }
    if (RenderConfig::instance_->mOcclusionDebug3D != 0) {
        box.DrawEdges(0xFF00FF00);
    }
    return 0;
}

float LayerOcclusionCPU::GetHiddenRate(const AABB& box) {
    AABB screen = box.ProjectWorldToScreen();
    float screenWidth = GraphicsDevice::instance_->GetWidth();
    float screenHeight = GraphicsDevice::instance_->GetHeight();
    screen.mMin.x = Clamp(screen.mMin.x, 0.0f, screenWidth);
    screen.mMin.y = Clamp(screen.mMin.y, 0.0f, screenHeight);
    screen.mMax.x = Clamp(screen.mMax.x, 0.0f, screenWidth);
    screen.mMax.y = Clamp(screen.mMax.y, 0.0f, screenHeight);
    float scaleX = 32.0f / (float)GraphicsDevice::instance_->GetWidth();
    float scaleY = 32.0f / (float)GraphicsDevice::instance_->GetHeight();
    int x0 = Clamp((int)floorf(screen.mMin.x * scaleX), 0, 31);
    int y0 = Clamp((int)floorf(screen.mMin.y * scaleY), 0, 31);
    int x1 = Clamp((int)ceilf(screen.mMax.x * scaleX), 0, 31);
    int y1 = Clamp((int)ceilf(screen.mMax.y * scaleY), 0, 31);
    return GetRectHiddenRate(x0, y0, x1, y1, screen.mMin.z);
}

int LayerOcclusionCPU::IsRectHidden(int x0, int y0, int x1, int y1, int level, float depth) {
    int left = x0 >> level;
    int right = x1 >> level;
    int bottom = y1 >> level;
    const float* map = mDepth[level];
    int width = 32 >> level;
    float bias = RenderConfig::instance_->mOcclusionZBias;
    for (int y = y0 >> level; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            float occluder = map[y * width + x];
            occluder += bias;
            if (depth <= occluder) {
                return 0;
            }
            if (level > 0) {
                return IsRectHidden(x0, y0, x1, y1, level - 1, depth);
            }
        }
    }
    return 1;
}

float LayerOcclusionCPU::GetRectHiddenRate(int x0, int y0, int x1, int y1, float depth) {
    const float* map = mDepth[0];
    float bias = RenderConfig::instance_->mOcclusionZBias;
    int hidden = 0;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float occluder = map[y * 32 + x];
            occluder += bias;
            if (depth > occluder) {
                hidden++;
            }
        }
    }
    return (float)hidden / (float)((x1 - x0 + 1) * (y1 - y0 + 1));
}

}  // namespace atn
