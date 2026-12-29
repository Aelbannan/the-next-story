#ifndef NW4R_DB_DBG_PRINT_BASE_H
#define NW4R_DB_DBG_PRINT_BASE_H

#include <nw4r/types_nw4r.h>

#include <nw4r/ut/ut_CharWriter.h>
#include <nw4r/ut/ut_Color.h>
#include <nw4r/ut/ut_Font.h>
#include <nw4r/ut/ut_list.h>

#include <revolution/MEM.h>

#include <cstdarg>

namespace nw4r
{
    namespace db
    {
        // Text that is queued during the frame and drawn by Flush. Each text
        // has its own life, counted in calls of Flush.
        //
        // Nothing in the game calls this class, and it has no strings and no
        // RTTI. The names of the class and of its members are descriptive.
        template <typename T>
        class DbgPrintBase
        {
        public:
            static DbgPrintBase* GetInstance();

            static void Create(void* buffer, u32 size, ut::Color color);
            static void Create(void* buffer, u32 size, const ut::Font* font, ut::Color color);

            void SetFont(const ut::Font* font);
            const ut::Font* GetFont() const;

            void SetTextColor(ut::Color color);
            ut::Color GetTextColor() const;

            // A negative size keeps the size of the font
            void SetFontSize(f32 size);
            f32 GetFontSize() const;

            void SetVisible(bool visible);
            bool IsVisible() const;

            void PrintfImpl(int x, int y, const T* format, ...);
            void PrintfImpl(int x, int y, int life, const T* format, ...);
            void VPrintfImpl(int x, int y, int life, const T* format, std::va_list vlist);
            void PutStringImpl(int x, int y, int life, const T* str, int length);

            void Printf(int x, int y, const T* format, ...);
            void Printf(int x, int y, int life, const T* format, ...);
            void VPrintf(int x, int y, int life, const T* format, std::va_list vlist);
            void PutString(int x, int y, int life, const T* str, int length);

            void Clear();
            void Flush();
            void Flush(int x, int y, int width, int height);

        private:
            struct StringNode
            {
                int x;         // at 0x0
                int y;         // at 0x4
                int life;      // at 0x8
                int length;    // at 0xC
                ut::Link link; // at 0x10
                T str[1];      // at 0x18, continues behind the struct
            };

        public:
            DbgPrintBase(ut::Color color, const ut::Font* font);
            ~DbgPrintBase();

        private:
            StringNode* GetFirstNode();
            StringNode* GetNextNode(StringNode* node);
            void DeleteNode(StringNode* node);

        public:
            static void CreateHeap(void* buffer, u32 size);
            static void* Destroy();

            static void* operator new(size_t size);
            static void operator delete(void* p);

        private:
            static int VSNPrintf(T* buffer, u32 count, const T* format, std::va_list vlist);

        private:
            const ut::Font* mFont; // at 0x0
            ut::List mStringList;  // at 0x4
            ut::Color mTextColor;  // at 0x10
            f32 mFontSize;         // at 0x14
            bool mIsVisible;       // at 0x18

            static MEMiHeapHead* sHeap;
            static DbgPrintBase* sInstance;
        };
    }
}

#endif
