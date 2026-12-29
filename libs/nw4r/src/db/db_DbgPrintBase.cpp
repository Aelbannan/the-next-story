#include <nw4r/db/db_DbgPrintBase.h>

#include <nw4r/ut/ut_TextWriterBase.h>

#include <revolution/GX.h>
#include <revolution/MTX.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace nw4r
{
    namespace db
    {
        template <typename T>
        MEMiHeapHead* DbgPrintBase<T>::sHeap;

        template <typename T>
        DbgPrintBase<T>* DbgPrintBase<T>::sInstance;

        template <>
        inline int DbgPrintBase<char>::VSNPrintf(char* buffer, u32 count, const char* format, std::va_list vlist)
        {
            return std::vsnprintf(buffer, count, format, vlist);
        }

        template <>
        inline int DbgPrintBase<wchar_t>::VSNPrintf(wchar_t* buffer, u32 count, const wchar_t* format, std::va_list vlist)
        {
            return std::vswprintf(buffer, count, format, vlist);
        }

        template <typename T>
        DbgPrintBase<T>* DbgPrintBase<T>::GetInstance()
        {
            return sInstance;
        }

        template <typename T>
        void DbgPrintBase<T>::Create(void* buffer, u32 size, ut::Color color)
        {
            CreateHeap(buffer, size);
            sInstance = new DbgPrintBase(color, NULL);
        }

        template <typename T>
        void DbgPrintBase<T>::Create(void* buffer, u32 size, const ut::Font* font, ut::Color color)
        {
            CreateHeap(buffer, size);
            sInstance = new DbgPrintBase(color, font);
        }

        template <typename T>
        void DbgPrintBase<T>::SetFont(const ut::Font* font)
        {
            mFont = font;
        }

        template <typename T>
        const ut::Font* DbgPrintBase<T>::GetFont() const
        {
            return mFont;
        }

        template <typename T>
        void DbgPrintBase<T>::SetTextColor(ut::Color color)
        {
            mTextColor = color;
        }

        template <typename T>
        ut::Color DbgPrintBase<T>::GetTextColor() const
        {
            return mTextColor;
        }

        template <typename T>
        void DbgPrintBase<T>::SetFontSize(f32 size)
        {
            mFontSize = size;
        }

        template <typename T>
        f32 DbgPrintBase<T>::GetFontSize() const
        {
            return mFontSize;
        }

        template <typename T>
        void DbgPrintBase<T>::SetVisible(bool visible)
        {
            mIsVisible = visible;
        }

        template <typename T>
        bool DbgPrintBase<T>::IsVisible() const
        {
            return mIsVisible;
        }

        template <typename T>
        void DbgPrintBase<T>::PrintfImpl(int x, int y, const T* format, ...)
        {
            std::va_list vlist;
            va_start(vlist, format);
            VPrintfImpl(x, y, 1, format, vlist);
            va_end(vlist);
        }

        template <typename T>
        void DbgPrintBase<T>::PrintfImpl(int x, int y, int life, const T* format, ...)
        {
            std::va_list vlist;
            va_start(vlist, format);
            VPrintfImpl(x, y, life, format, vlist);
            va_end(vlist);
        }

        template <typename T>
        void DbgPrintBase<T>::VPrintfImpl(int x, int y, int life, const T* format, std::va_list vlist)
        {
            // The formatted text is taken from the other end of the heap than
            // the node that keeps it
            const int align = life == 1 ? -4 : 4;

            // Both the formatted text and the node must fit
            const u32 count = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(StringNode)) / 2;

            MEMSetGroupIDForExpHeap(sHeap, 0);
            T* buffer = static_cast<T*>(MEMAllocFromExpHeapEx(sHeap, count, align));

            if (buffer != NULL)
            {
                int length = VSNPrintf(buffer, count, format, vlist);
                PutStringImpl(x, y, life, buffer, length);
                MEMFreeToExpHeap(sHeap, buffer);
            }
        }

        template <typename T>
        void DbgPrintBase<T>::PutStringImpl(int x, int y, int life, const T* str, int length)
        {
            const u32 size = length + offsetof(StringNode, str);
            int align;

            if (life == 1)
            {
                align = 4;
            }
            else
            {
                align = -4;
            }

            MEMSetGroupIDForExpHeap(sHeap, 0);
            StringNode* node = static_cast<StringNode*>(MEMAllocFromExpHeapEx(sHeap, size, align));

            if (node == NULL)
            {
                return;
            }

            node->x = x;
            node->y = y;
            node->life = life;
            node->length = length;
            std::memcpy(node->str, str, length);

            ut::List_Append(&mStringList, node);
        }

        template <typename T>
        void DbgPrintBase<T>::Printf(int x, int y, const T* format, ...)
        {
            std::va_list vlist;
            va_start(vlist, format);
            VPrintfImpl(x, y, 1, format, vlist);
            va_end(vlist);
        }

        template <typename T>
        void DbgPrintBase<T>::Printf(int x, int y, int life, const T* format, ...)
        {
            std::va_list vlist;
            va_start(vlist, format);
            VPrintfImpl(x, y, life, format, vlist);
            va_end(vlist);
        }

        template <typename T>
        void DbgPrintBase<T>::VPrintf(int x, int y, int life, const T* format, std::va_list vlist)
        {
            VPrintfImpl(x, y, life, format, vlist);
        }

        template <typename T>
        void DbgPrintBase<T>::PutString(int x, int y, int life, const T* str, int length)
        {
            PutStringImpl(x, y, life, str, length);
        }

        template <typename T>
        void DbgPrintBase<T>::Clear()
        {
            if (sHeap != NULL)
            {
                StringNode* next;

                for (StringNode* node = GetFirstNode(); node != NULL; node = next)
                {
                    next = GetNextNode(node);
                    DeleteNode(node);
                }
            }

            NW4R_UT_LIST_INIT(mStringList, StringNode);
        }

        template <typename T>
        void DbgPrintBase<T>::Flush()
        {
            ut::TextWriterBase<T> writer;

            if (mFont == NULL)
            {
                return;
            }

            writer.SetFont(*mFont);
            writer.SetTextColor(mTextColor);

            if (mFontSize >= 0.0f)
            {
                writer.SetFontSize(mFontSize);
            }

            writer.SetupGX();

            StringNode* next;

            for (StringNode* node = GetFirstNode(); node != NULL; node = next)
            {
                next = GetNextNode(node);

                if (mIsVisible)
                {
                    writer.SetCursor(node->x, node->y);
                    writer.Print(node->str, node->length);
                }

                if (--node->life <= 0)
                {
                    DeleteNode(node);
                }
            }
        }

        template <typename T>
        void DbgPrintBase<T>::Flush(int x, int y, int width, int height)
        {
            f32 left = x;
            f32 top = y;
            f32 right = x + width;
            f32 bottom = y + height;

            Mtx44 projMtx;
            C_MTXOrtho(projMtx, top, bottom, left, right, 0.0f, 1.0f);
            GXSetProjection(projMtx, GX_ORTHOGRAPHIC);

            Mtx posMtx;
            PSMTXIdentity(posMtx);
            GXLoadPosMtxImm(posMtx, GX_PNMTX0);
            GXSetCurrentMtx(GX_PNMTX0);

            Flush();
        }

        template <typename T>
        DbgPrintBase<T>::DbgPrintBase(ut::Color color, const ut::Font* font)
            : mFont(font), mTextColor(color), mFontSize(-1.0f), mIsVisible(true)
        {
            NW4R_UT_LIST_INIT(mStringList, StringNode);
        }

        template <typename T>
        DbgPrintBase<T>::~DbgPrintBase()
        {
        }

        template <typename T>
        typename DbgPrintBase<T>::StringNode* DbgPrintBase<T>::GetFirstNode()
        {
            return static_cast<StringNode*>(ut::List_GetFirst(&mStringList));
        }

        template <typename T>
        typename DbgPrintBase<T>::StringNode* DbgPrintBase<T>::GetNextNode(StringNode* node)
        {
            return static_cast<StringNode*>(ut::List_GetNext(&mStringList, node));
        }

        template <typename T>
        void DbgPrintBase<T>::DeleteNode(StringNode* node)
        {
            ut::List_Remove(&mStringList, node);
            MEMFreeToExpHeap(sHeap, node);
        }

        template <typename T>
        void DbgPrintBase<T>::CreateHeap(void* buffer, u32 size)
        {
            sHeap = MEMCreateExpHeap(buffer, size);
        }

        template <typename T>
        void* DbgPrintBase<T>::Destroy()
        {
            void* buffer = NULL;

            if (sHeap != NULL)
            {
                delete sInstance;

                buffer = sHeap;
                MEMDestroyExpHeap(sHeap);

                sHeap = NULL;
                sInstance = NULL;
            }

            return buffer;
        }

        template <typename T>
        void* DbgPrintBase<T>::operator new(size_t size)
        {
            MEMSetGroupIDForExpHeap(sHeap, 0);
            return MEMAllocFromExpHeap(sHeap, size);
        }

        template <typename T>
        void DbgPrintBase<T>::operator delete(void* p)
        {
            MEMFreeToExpHeap(sHeap, p);
        }

        template class DbgPrintBase<char>;
        template class DbgPrintBase<wchar_t>;
    }
}
