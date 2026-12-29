#!/usr/bin/env python3
"""Static anti-code-smell linter for decompiled C/C++ files.

Inspired by Aelbannan/xenoblade's pi_harness/lint.py + smell_scan.py.
Designed as a hard verification gate for automated/cheap decomp agents so they
cannot 'cheat' a match with handwritten vtables, raw pointer arithmetic, void*
hacks, fake stack buffers, inline asm, SJIS-breaking characters, or fakematch
tricks.

Modes:
  - Full-file (default): checks every line of the given file(s).
  - Delta-only (--git-diff): checks only lines added/modified vs git HEAD.
  - Strict (--strict): ignores // lint:allow(...) suppressions (for cheap agents).

Usage:
  python tools/lint_decomp.py src/atn/ParseTree.cpp include/atn/ParseTree.h
  python tools/lint_decomp.py --strict src/atn/ParseTree.cpp
  python tools/lint_decomp.py --git-diff --strict
"""

from __future__ import annotations

import argparse
import difflib
import re
import subprocess
import sys
from pathlib import Path
from typing import List, Optional, Tuple

# (rule_id, regex, message, cpp_only)
CODE_RULES: List[Tuple[str, re.Pattern, str, bool]] = [
    (
        "handwritten-vtable",
        re.compile(r"\b(__vt__|vtable|vtbl)\b", re.IGNORECASE),
        "Handwritten vtable symbol/struct detected; use real C++ virtual methods and inheritance.",
        False,
    ),
    (
        "manual-vcall",
        re.compile(r"\(\s*\*\s*\([^)]*\(\s*\*\s*\)"),
        "Manual function-pointer/vtable call cast detected; call a real virtual method instead.",
        False,
    ),
    (
        "ptr-arith-cast",
        re.compile(
            r"\(\s*(?:const\s+)?(?:unsigned\s+|signed\s+)?(?:char|u8|s8|uint8_t|int8_t|void)\s*\*\s*\)\s*[A-Za-z_]\w*\s*[+-]"
        ),
        "Raw byte/void* pointer arithmetic detected; define proper struct/class fields in the header.",
        False,
    ),
    (
        "deref-offset-cast",
        re.compile(r"\*\s*\(\s*[A-Za-z_][\w\s\*]*\*\s*\)\s*\(\s*\("),
        "Offset-cast dereference (*(T*)((...)+off)) detected; define a named member field instead.",
        False,
    ),
    (
        "void-ptr",
        re.compile(r"\(\s*void\s*\*\s*\)|\bvoid\s*\*\s*\*|\bvoid\s*\*\s*[A-Za-z_]\w*"),
        "void* cast/param/variable detected; use a concrete class/struct pointer.",
        False,
    ),
    (
        "reinterpret-cast",
        re.compile(r"\breinterpret_cast\s*<"),
        "reinterpret_cast detected; use proper types or inheritance.",
        False,
    ),
    (
        "inline-asm",
        re.compile(r"\b(__asm|asm)\b\s*[\{\(]|\bDECOMP_ASM_INSN_(?:BEGIN|END)\b"),
        "Inline assembly / asm shim detected; write pure C/C++.",
        False,
    ),
    (
        "volatile-fake-stack",
        re.compile(
            r"\bvolatile\b[^;]*\b(?:char|u8|s8)\b[^;]*\[|"
            r"\b(?:u8|s8|char)\s+(?:sp|stack|pad_stack)\d*\s*\[\s*(?:0x[0-9A-Fa-f]+|\d+)"
        ),
        "Volatile/fake stack padding buffer detected; fix local variable types/scopes instead.",
        False,
    ),
    (
        "register-keyword",
        re.compile(r"\bregister\b|asm\s*\(\s*\"r"),
        "register keyword / GPR binding detected; let mwcc allocate registers naturally.",
        False,
    ),
    (
        "codegen-macro",
        re.compile(r"\b(?:DECOMP_PPC_|DECOMP_FORCELITERAL|DECOMP_FORCEACTIVE)\w*"),
        "DECOMP_* codegen-steering macro detected.",
        False,
    ),
    (
        "section-attr",
        re.compile(r"__declspec\s*\(\s*section|__attribute__\s*\(\s*\(\s*section"),
        "Manual section attribute detected; fix splits.txt instead.",
        False,
    ),
    (
        "hardcoded-ram-addr",
        re.compile(r"\(\s*[A-Za-z_][\w\s\*]*\*\s*\)\s*0x8[01][0-9a-fA-F]{6}\b"),
        "Hardcoded Wii RAM address cast detected; declare an extern symbol instead.",
        False,
    ),
    (
        "decompiler-leftover",
        re.compile(
            r"\b(M2C_[A-Z0-9_]+|temp_r\d+|var_r\d+|sp(?=[0-9A-Fa-f]*\d)[0-9A-Fa-f]{2,}|"
            r"uVar\d+|iVar\d+|param_\d+|DAT_8[01][0-9a-fA-F]{6}|"
            r"unk[0-9A-Fa-f]+|Unk(?:Class_[0-9A-Fa-f]+|VirtualFunc\d+|Struct[0-9A-Fa-f]+))\b"
        ),
        "Raw m2c/Ghidra/unk placeholder identifier detected; use meaningful C++ names.",
        False,
    ),
    (
        "cpp-free-ctor",
        re.compile(r"__[cd]t__"),
        "C-style free constructor/destructor (__ct__/__dt__) detected; use a real C++ member ctor/dtor.",
        True,
    ),
    (
        "init-cast-side-effect",
        re.compile(r"(?:reinterpret_cast|static_cast)\s*<[^>]+>\s*\([^()]*\w\s*=(?!=)"),
        "Assignment inside cast (init-list store-ordering fakematch trick) detected.",
        True,
    ),
]

# Checked only on new or changed lines (--git-diff, --staged): older files still contain these,
# so clean_tier.py, which lints whole files, does not enforce them.
NEW_CODE_RULES: List[Tuple[str, re.Pattern, str]] = [
    (
        "overlay-struct",
        re.compile(r"\bstruct\s+\w*(?:View|Payload|Vtable\w*|AtZero|At[0-9A-F]{2,})\b\s*(?::[^;{]*)?\{"),
        "Overlay struct detected; add the members to the real class instead.",
    ),
    (
        "vtable-member",
        re.compile(r"\*\s*m(?:Vtable|Vtbl)\b"),
        "Handwritten vtable pointer detected; use real C++ virtual methods and inheritance.",
    ),
    (
        "float-label",
        re.compile(r"\bextern\s+(?:\"C\"\s+)?(?:const\s+)?(?:float|double|f32|f64)\s+lbl_8[0-9A-Fa-f]{7}\b"),
        "Float constant read through its label; write the literal instead.",
    ),
    (
        "vector-out-param",
        re.compile(r"\bvoid\s+\w+\s*\(\s*(?:atn::)?(?:Vector[234]|Matrix\dx4)\s*\*\s*(?:out|result)\b"),
        "Hidden return pointer written as a parameter; return the vector or matrix by value.",
    ),
    (
        "free-control-method",
        re.compile(r"extern\s+\"C\"[^;{(]*\(\s*[^,)]*\bControlBase\s*\*[^)]*\)\s*\{"),
        "Method written as a free function; make it a member of its class.",
    ),
]

RAW_RULES: List[Tuple[str, re.Pattern, str]] = [
    (
        "no-pragmas",
        re.compile(r"^\s*#\s*pragma\s+(?!once\b)"),
        "Preprocessor #pragma detected (codegen steering); configure flags in configure.py instead.",
    ),
    (
        "no-if0",
        re.compile(r"^\s*#\s*if\s+0\b"),
        "#if 0 block detected (can hide symbols/code from diffs).",
    ),
    (
        "no-asm-include",
        re.compile(r'#\s*include\s*[<"][^>"]+\.s[>"]'),
        ".s assembly include detected; write C/C++ instead.",
    ),
]

# Copy operators of these types are inline asm in the original: the game's copies use
# fixed registers (f1, f2, ...) in any context, which compiled C++ does not reproduce.
# Only paired-single/float moves inside these headers are exempt.
_VECTOR_COPY_HEADERS = {
    "include/atn/Vector2.h",
    "include/atn/Vector3.h",
    "include/atn/Vector4.h",
    # Copied with the fixed registers f1 and f2 like a Vector4; 0x80321724 only matches with its own operator=.
    "include/atn/Quaternion.h",
    "include/atn/Matrix3x4.h",
    "include/atn/Matrix4x4.h",
}
_RE_VECTOR_COPY_LINE = re.compile(
    r"^\s*(?:asm \{|register (?:const )?Quaternion\* (?:src = &other|dst = this);"
    # Vector3 and Vector4: pointers to the first coordinate. With them 14 functions like 0x802BC240 match, not with the
    # pointers to the class.
    r"|register const float\* src = &other\.x;|register float\* dst = &x;"
    # Matrix3x4 and Matrix4x4: pointers to float too. With them 0x80513EC8, 0x80090C58, 0x800910D4 and 0x80091C10 match, not
    # with the pointers to the class.
    r"|register const float\* src = \(const float\*\)&other;|register float\* dst = \(float\*\)this;)\s*$"
)

# Lines that one file needs because the original has them too. Both were checked in the game's code and approved.
_APPROVED_LINES = {
    # The C++ standard gives these types: ios_base::init(void*) and void*& ios_base::pword(int). ios_base is no template, so
    # its member for the stream buffer cannot name the type either (0x8068B610 stores it, 0x8068B50C frees the pwords).
    "include/std/ios.h": re.compile(r"^    void(?: init\(void\* sb\);|\*\* mPwords;|\* mRdbuf;)\s*(?://.*)?$"),
    # The C++ standard gives num_put::do_put(..., const void*): the slot of the virtual table at 0x80783C28 with 0x8023FD90,
    # which writes an address as hexadecimal digits with "0x" and a width of 10.
    "include/std/num_put.h": re.compile(
        r"^\s+(?:virtual iter_type do_put\(iter_type out, ios_base& str, char_type fill, )?const void\* value\) const(?:;\s*(?://.*)?| \{)\s*$"
    ),
    # MinMax: the same load, ps_sel and store sequence with the fixed registers f0 to f9 in 0x8008F5F8 (seven copies),
    # 0x8008EEDC, 0x800B5994, 0x800B7090 and others. Its psq_lu and psq_stu add 0 to the address, which only asm does.
    # MinVector, MaxVector: the same kind of sequence with the fixed registers f0 to f7 in 0x80070C98 and 0x80058EE4.
    "include/atn/AABB.h": re.compile(
        r"^(?:inline void MinMax\(register Vector3\* outMin, register Vector3\* outMax,"
        r"|\s+register const Vector3\* src, register const Vector3\* min,"
        r"|\s+register const Vector3\* max\) \{"
        r"|inline void (?:Min|Max)Vector\(register Vector3\* out, register const Vector3\* a, register const Vector3\* b\) \{"
        r"|    asm \{)\s*$"
    ),
    # The buffer holds characters of any size, codecvt and do_read take its bytes as char*: do_read is called with a size
    # in bytes from the wide buffer too. No arithmetic is done on the converted pointer.
    "include/std/bufferedbuf.h": re.compile(
        r"^\s+(?:char\* to = \(char\*\)this->gptr\(\);|mExtEnd = \(char\*\)this->pptr\(\);"
        r"|int n = do_read\(\(char\*\)this->gptr\(\), \(mSize - kept\) \* sizeof\(charT\)\);)\s*$"
    ),
    # Network messages have no padding: 0x804F4A48 to 0x804F4A90 read words at +0x09 to +0x25. mwcc ignores
    # __attribute__((packed)); the pragma sets the layout, it does not steer the code.
    "src/MP/Manager2.cpp": re.compile(r"^#pragma pack\((?:push, 1|pop)\)\s*$"),
    # Boost 1.34 (sp_counted_base_cw_ppc.hpp) counts with lwarx and stwcx., which no C++ makes. The game has the loops at
    # 0x80540B64 and 0x80540C4C (increment) and between sync and isync at 0x8053D540 and 0x8053D57C (decrement).
    "include/boost/detail/sp_counted_base.h": re.compile(
        r"^(?:inline (?:void atomic_increment|long atomic_decrement)\(register long\* pw\) \{"
        r"|    register int a;|    asm \{)\s*$"
    ),
    # SetSceneColors: the same paired singles with the same registers at 0x8009C05C and 0x8009C2F8. They set GQR6 and use
    # it to read and write bytes, which no C++ makes.
    "src/atn/ModelDraw.cpp": re.compile(
        r"^    (?:register (?:const Color\*|GXColor\*|float) \w+ = [^;]+;|asm \{)\s*$"
    ),
    # Copy and fill of the network library: the counted loops load the counter (mtctr, bdnz) without a test for zero, e.g.
    # 0x80698B4C and 0x80698E68. No loop in C gave that with this compiler; with asm loops both functions match.
    "src/revoex/netmemcpy.c": re.compile(
        r"^(?:\s+asm \{|\s+register (?:u32|u8\*|const u8\*) \w+(?: = [^;]+)?;)\s*$"
    ),
    "src/revoex/netmemset.c": re.compile(
        r"^(?:\s+asm \{"
        r"|\s+register (?:u32|u8\*) \w+(?: = [^;]+)?;"
        r"|static inline void FillSmall\(u8\* dst, register u32 value, u32 size\) \{"
        r"|void\* NETMemSet\(void\* dst, register u32 value, u32 size\) \{)\s*$"
    ),
    # ReadScaledValue: OSSetGQR6 sets the scale (0x80472050, 0x800B4824, 0x800B4948) and psq_l with GQR6 reads the values
    # (0x8047202C, 0x80471FD0, 0x800B495C and eight more), which no C++ makes.
    "include/atn/MathUtil.h": re.compile(
        r"^(?:inline float ReadScaledValue\(register const short\* value\) \{"
        r"|    register float result;|    asm \{)\s*$"
    ),
    # HermitePS: the keys of an animation curve, read with psq_l and GQR6 too.
    "src/atn/ChunkFile.cpp": re.compile(
        r"^(?:asm float HermitePS\(register const short\* start, register const short\* end, register const float\* basis,"
        r"|\s+register float frame, register float length\) \{)\s*$"
    ),
    # ClipPolygon: a whole function in paired singles with two results of compares in cr0 and cr1, joined by mcrf, and a
    # reciprocal estimate (fres) without the steps that make it exact.
    # FastMax: fsubs and fsel (0x800B55C4, 0x800B55CC) with the difference and the result in one register.
    "src/atn/LayerOcclusionCPU.cpp": re.compile(
        r"^(?:static inline float FastMax\(register float a, register float b\) \{"
        r"|    register float result;|    asm \{"
        r"|asm static void ClipPolygon\(register const Plane2& plane, register const Vector3\* points, register int count,"
        r"|\s+register Vector3\* out, register int\* numOut\) \{)\s*$"
    ),
    # Sums of weighted matrices: whole functions with whole matrices loaded by psq_lux and psq_lu and scaled by ps_muls0
    # (0x80099F74, 0x8009A018), which no C++ makes.
    "src/atn/ModelCalcMatrix.cpp": re.compile(
        r"^(?:asm void BlendMatricesPS\(register const MatrixWeightT<[23]>\* blend, "
        r"register const Matrix3x4\* matrices,"
        r"|\s+register Matrix3x4\* out, register int count\) \{)\s*$"
    ),
    # Init (0x8068B770) and WideInit (0x8068BD60) call even the smallest functions: operator new and delete with a place
    # (8 and 4 bytes), pubsetbuf, tie and setf. No other form was found that gives this; approved for these two functions.
    "MSL_CPP/MSL_Common/iostream.cpp": re.compile(r"^#pragma dont_inline (?:on|reset)\s*$"),
    # The packets have no padding: the words at +0x0F of a packet are stored at odd addresses (0x806FBF54, 0x806FCE20).
    # The pragma sets the layout, it does not steer the code.
    "natneg/nninternal.h": re.compile(r"^#pragma pack\((?:1)?\)\s*$"),
    # Four enums that the library stores in one or two bytes (0x8068B610, 0x8068DCF8, 0x800E2064), while the game is
    # built with enums of the size of int. The pragma sets their size, it does not steer the code. Approved by the
    # project owner.
    "std/ios.h": re.compile(r"^#pragma (?:push|pop|enumsalwaysint off)\s*$"),
}

# C++ requires void* in these declarations.
_RE_ALLOC_OPERATOR = re.compile(
    r"\bvoid\s*\*\s*(?=operator\s+new\b)|(?<=\()\s*void\s*\*\s*\w*(?=[^()]*\))"
)

# These methods take void*: their names in LastWorld_tools.rso contain it
# (e.g. GroupClear__Q23atn13EffectManagerFPCviUi).
# nbEffGroup only stores its key, which is the key that GroupClear and its siblings compare, and callers pass
# addresses of different types.
# The names of GroupSetColor, GroupSkip and GroupSetStepScale are descriptive; they compare the key with the same member
# (+0x08) as GroupCheck and GroupClear, and set the color, the count and the speed of the effects found.
_RSO_VOID_POINTER_METHODS = {
    "include/atn/EffectManager.h": re.compile(
        r"\b(?:GroupCheck|GroupClear|GroupSetFlag|PlayEx|nbEffGroup|"
        r"GroupSetColor|GroupSkip|GroupSetStepScale|GroupClrFlag|UpdateEfpInfo|GroupSetSpeed)\([^()]*(?:\)|,\s*$)"
    ),
    # The definitions. GroupClrFlag and UpdateEfpInfo have their types in LastWorld_tools.rso too; GroupSetSpeed compares
    # the same key (+0x08) and sets the speed.
    "src/atn/EffectManager.cpp": re.compile(
        r"^(?:int|void|unsigned int) EffectManager::(?:GroupCheck|GroupClear|GroupSetFlag|GroupClrFlag|PlayEx|"
        r"UpdateEfpInfo|GroupSetColor|GroupSkip|GroupSetSpeed|GroupSetStepScale)\([^()]*(?:\)|,\s*$)"
    ),
    "include/atn/MemoryManager.h": re.compile(r"\bFree\([^()]*\);"),
    "include/atn/Loader.h": re.compile(r"\bFreeFile\([^()]*\);"),
    "src/atn/Loader.cpp": re.compile(r"^void Loader::FreeFile\(void\* buffer\) \{"),
}

# One word of Inventory::IdWait holds the address of an ArmsParam (0x80446118), an EquipParam (0x804463F0) or a
# db::Item (0x80446604), stored without an adjustment. They cannot have a base class with members in common: the first
# two start with the floats of BattleParam, the last with the bytes of db::SkillBase. With a union in its place the
# std::sort functions of the list do not match.
_ACTION_AREA_CALLBACK = r"^\s*void %s\(MapArea\* area, (?:const )?void\* \w+\)%s"
_RECORD_VOID_POINTERS = {
    "include/Inventory.h": re.compile(
        r"^\s*(?:const void\* mParam;|IdWait\(int id = 0, short num = 1, short rate = 10, const void\* param = 0\))"
    ),
    # Owner of a sound. It is only stored and compared, never used as an object, and it has no common class: GameTask is an
    # atn::Task (0x803A47A4), but the slot of an item has neither a virtual table nor a base class and passes its own
    # address (0x8044E7E4, 0x8044EC2C, 0x8044ED2C).
    "include/atn/SoundManager.h": re.compile(
        r"^\s*(?:const void\* mNextOwner;|void StopOwner\(const void\* owner, int fadeFrames\);)"
    ),
    "include/atn/SoundCore.h": re.compile(r"^\s*const void\* mOwner;"),
    "src/atn/SoundManager.cpp": re.compile(r"^void SoundManager::StopOwner\(const void\* owner, int fadeFrames\) \{"),
    # Callbacks of the DWC library, whose types end with void* param (the DWC...Callback types in dwc/dwc.h). The manager
    # passes these functions to the library (0x80509F4C, 0x8050AB5C, 0x8050B228, 0x8050CFCC).
    "src/atn/net/Manager.cpp": re.compile(
        r"^(?:void|int) Manager::(?:OnSend|OnRecv|OnConnectionClosed|OnLogin|OnSetFriend|OnDeleteFriend|"
        r"OnUpdateServers|OnRecvTimeout|OnFriendStatus|OnSuspendMatch|OnPing|OnConnect|OnNewClient|OnEvalPlayer|"
        r"OnReservation)"
        r"\([^()]*, void\* param\) \{\}?\s*$"
    ),
    # The same. EvaluateFunc and AcceptFunc get the last argument of DWCEvalPlayerCallback and DWCReservationCallback
    # unchanged (0x8050B760, 0x8050B780).
    "include/atn/net/Manager.h": re.compile(
        r"^\s*(?:static (?:void|int) (?:OnSend|OnRecv|OnConnectionClosed|OnLogin|OnSetFriend|OnDeleteFriend|"
        r"OnUpdateServers|OnRecvTimeout|OnFriendStatus|OnSuspendMatch|OnPing|OnConnect|OnNewClient|OnEvalPlayer|"
        r"OnReservation)"
        r"|typedef int \(\*(?:EvaluateFunc|AcceptFunc)\))\([^()]*, void\* param\);\s*$"
    ),
    # The two functions of the game for EvaluateFunc and AcceptFunc, and the one for EventHookList::Func (see below).
    "src/MP/Manager2.cpp": re.compile(
        r"^int (?:EvaluateMatch\(int server|AcceptMember\(const unsigned char\* data), void\* param\)(?:;| \{)\s*$"
        r"|^void Manager2::OnEvent\(int type, void\* target, void\* param\) \{"
    ),
    # Allocators for the libraries, which give the types: DWCAllocEx and DWCFreeEx of dwc/dwc_memfunc.h (0x80508DA0)
    # and the alloc and free of SOLibraryConfig in revolution/SO.h (0x80508FB0).
    "include/atn/net/DwcAllocator.h": re.compile(
        r"^(?:void\* (?:AllocDwc\(int name, u32 size, int align|AllocSocket\(u32 name, s32 size)"
        r"|void (?:FreeDwc\(int name, void\* block, u32 size|FreeSocket\(u32 name, void\* block, s32 size))\);"
    ),
    "src/atn/net/DwcAllocator.cpp": re.compile(
        r"^(?:void\* (?:AllocDwc\(int name, u32 size, int align|AllocSocket\(u32 name, s32 size)"
        r"|void (?:FreeDwc\(int name, void\* buffer, u32 size|FreeSocket\(u32 name, void\* buffer, s32 size))\) \{"
    ),
    # Callbacks for WPADRegisterAllocator, whose types the library gives: WUDAllocFunc is void* (*)(u32) and WUDFreeFunc is
    # BOOL (*)(void*) (0x800DDA70 and the constructor of atn::WiiPad).
    "src/atn/WiiPad.cpp": re.compile(
        r"^static (?:void\* AllocCallback\(u32 size\)|BOOL FreeCallback\(void\* block\)) \{"
    ),
    # source is what PlayEx gets as its const void*: the model or one of
    # its matrices, told apart by the type (0x8023AE34).
    "src/atn/EffectManager.cpp": re.compile(
        r"^\s+const void\* source = info->mModel;\s*$"
    ),
    # Functions whose types other code fixes: the SDK's MEMAllocatorFunc gives those of the three allocator callbacks,
    # alloc.c of the MSL calls __sys_alloc and __sys_free, and operator delete hands its void* on to Free (0x80083AD4).
    "src/atn/MemoryManager.cpp": re.compile(
        r"^(?:static void\* AllocMem[12]\(MEMAllocator\* allocator, u32 size\)"
        r"|static void FreeBlock\(MEMAllocator\* allocator, void\* block\)"
        r"|extern \"C\" void\* __sys_alloc\(unsigned long size\)"
        r"|extern \"C\" void __sys_free\(void\* block\)"
        r"|void MemoryManager::Free\(void\* memory\)) \{"
    ),
    # Buffer of a request to load or save. The same member takes a net::UserData (0x804F7ECC, 0x804F7EF4) and a
    # GameSaveWriteBuffer (0x80502730), which have no common class; it only goes to memcpy or Start, together with a size.
    "include/MP/SaveLoad.h": re.compile(
        r"^\s*(?:void\* mBuffer;|Request\(RequestType type, void\* buffer, int size\) :|"
        r"int AddRequest\(RequestType type, void\* buffer, int size\);)"
    ),
    "src/MP/SaveLoad.cpp": re.compile(r"^int SaveLoad::AddRequest\(RequestType type, void\* buffer, int size\) \{"),
    # Callbacks of the actions for MapManager::ForEachArea (see _AREA_CALLBACK_LINES). The type information gives their
    # exact types (0x8075ECA8, 0x8075ED68, 0x8075F068, 0x8075F12C), for example
    # boost::_mfi::mf2<void, Event::ActionCameraEffect, MapArea*, const void*>.
    "include/Event/ActionCamera.h": re.compile(_ACTION_AREA_CALLBACK % ("SetArea(?:Fog|Haze)", ";")),
    "include/Event/ActionMisc.h": re.compile(_ACTION_AREA_CALLBACK % ("SetArea(?:ColorMatrix|Reflect)", ";")),
    "src/Event/ActionCamera.cpp": re.compile(_ACTION_AREA_CALLBACK % ("ActionCameraEffect::SetArea(?:Fog|Haze)", r" \{")),
    "src/Event/ActionMisc.cpp": re.compile(
        _ACTION_AREA_CALLBACK % ("(?:ActionColorMatrix::SetAreaColorMatrix|ActionMapReflect::SetAreaReflect)", r" \{")
    ),
    # Callback for atn::RenderManager, whose type information gives its exact type (0x807901D8, string 0x80756690):
    # atn::Scene *(*)(atn::Sphere, void *). ForEachArea hands its last argument on to the callbacks of _AREA_CALLBACK_LINES.
    "src/MapManager.cpp": re.compile(
        r"^(?:atn::Scene\* MapManager::FindSceneCallback\(atn::Sphere sphere, void\* arg\)"
        r"|void MapManager::ForEachArea\(const AreaCallback& callback, void\* arg\)) \{"
    ),
    # Callback of ChunkFile. The type information of LoadModel gives its exact type (0x80755D80):
    # void (*)(void *, const atn::ChunkHeader *, void *). Fix hands its last argument on as the first void*.
    "include/atn/ChunkFile.h": re.compile(
        r"^\s*void Fix\(char\* buffer, unsigned int size, Callback callback, void\* arg\);"
    ),
    "src/atn/ChunkFile.cpp": re.compile(
        r"^void ChunkFile::Fix\(char\* buffer, unsigned int size, Callback callback, void\* arg\) \{"
    ),
    "src/atn/LH_Model.cpp": re.compile(
        r"^static inline void OnChunk\(void\* arg, const ChunkHeader\* header, void\* data\) \{"
    ),
    # Pointers into the FIFO of the graphics chip, whose type the library gives: GXGetFifoPtrs(const GXFifoObj*, void**,
    # void**) and GXEnableBreakPt(void*). They are only read, kept in the queue and passed on (0x80071AFC, 0x80072BDC).
    "src/atn/GraphicsDevice.cpp": re.compile(
        r"^\s*void\* (?:mWritePtr|readPtr|writePtr);"
    ),
    # Callbacks that main sets for a frame. The type information gives their exact type (0x80756168): void (*)(void *).
    # mSceneCallback is atn::Scene *(*)(atn::Sphere, void *) (0x807901D8); SetSceneCallback stores the void* for it (+0x314).
    "include/atn/RenderManager.h": re.compile(
        r"^\s*(?:typedef boost::function<void\(void\*\)> Function;"
        r"|FrameCallbackEntry\(Function function = Function\(\), void\* arg = 0\) : |void\* mArg;"
        r"|void (?:SetFrameBeginCallback|SetLayersEndCallback)\(FrameCallbackEntry::Function function, void\* arg\) \{"
        r"|void SetSceneCallback\(SceneCallback callback, void\* arg\) \{|void\* mSceneCallbackParam;)"
    ),
    "src/main.cpp": re.compile(r"^static void (?:OnFrameStart|OnFrameEnd)\(void\*\) \{"),
    # Texture of a character of the console's font, whose type the library gives: OSGetFontTexture(const char*, void**, ...)
    # and GXInitTexObj(GXTexObj*, void*, ...). It is only passed from one to the other (0x803646C4).
    "include/ErrorManager.h": re.compile(r"^\s*void LoadFontTexture\(void\* texture\);"),
    "src/ErrorManager.cpp": re.compile(
        r"^(?:void ErrorManager::LoadFontTexture\(void\* texture\) \{|\s*void\* texture;)\s*$"
    ),
    # Object and parameters of an event, which depend on its number. The game has one copy of this function (0x8014F860),
    # called for event 9 with an int (0x8014F698) and for event 14 with a DamageEvent; others pass a GimmickCommon.
    # It hands both on to the functions of the list; the only one is 0x804EB938, which reads them by the event.
    "include/EventHookList.h": re.compile(
        r"^\s*(?:void Call\(int type, void\* target, void\* param\) const \{"
        r"|typedef void \(\*Func\)\(int type, void\* target, void\* param\);)"
    ),
    "include/MP/Manager2.h": re.compile(r"^\s*static void OnEvent\(int type, void\* target, void\* param\);"),
    "src/Inventory.cpp": re.compile(r"^static inline void AddCandidate\([^()]*, const void\* param\) \{"),
    # Copies of the arguments of PlayEx (0x8023A680) and GroupClear (0x80239DAC), see _EFFECT_POINTER_LINE.
    "include/atn/EffectManager.h": re.compile(r"^\s*const void\* (?:mSource|mKey);"),
}

# Step to the next record of a list whose records have different lengths; the length in bytes is in the data of the
# game, so the address has to be counted in bytes. 0x8039CCB4 is only "size = table[command->mId]; return command + size"
# with the table of 0x8074ED24, and the commands follow each other in the script file without padding.
_BYTE_STEP_LINES = {
    "src/GameEventScript.cpp": re.compile(
        r"^\s*return \(const gs::Command\*\)\(\(const char\*\)command \+ sCommandSizes\[command->mId\]\);\s*$"
    ),
    # The commands follow behind the EventScript in the file. 0x8039CCD0, 0x8039DB2C, 0x8039E328 and 0x8039EBB8 match with
    # the offset in bytes; "this + 1", "&this[1]" and an array of length 0 at the end all give other code.
    "include/gs/EventScript.h": re.compile(
        r"^\s*const Command\* GetCommands\(\) const \{ "
        r"return \(const Command\*\)\(\(const char\*\)this \+ sizeof\(EventScript\)\); \}\s*$"
    ),
}

# Functions for MapManager::ForEachArea, which calls them for every area of all maps and passes the second argument on
# unchanged. The eleven functions of Event::Manager get objects of nine types that have nothing in common (BackupData,
# AreaRestore, ColorMatrixBlend, atn::Light, GodRay, atn::Color, atn::CoverageMap, ...).
_AREA_CALLBACK_LINES = {
    "src/Event/Manager.cpp": re.compile(
        r"^static void (?:(?:Save|Restore)AreaBackup|SetArea(?:CloudMap|SunLight|GodRay|SurroundLight|AmbientLight)"
        r"|BlendAreaColorMatrix|RestoreAreaSurroundLight|TurnAreaLight|ScaleAreaLight)\(MapArea\* area, void\* data\) \{\s*$"
    ),
    # The type information of the boost::function in this file gives the exact type: void (*)(MapArea *, void *)
    # (0x80753168).
    "src/gmk/Fireworks.cpp": re.compile(r"^static void SetAreaCloudMap\(MapArea\* area, void\* data\) \{\s*$"),
    # The same type: 0x80420178, 0x80422808 and 0x8041CFF8 of Fireworks use one stored_vtable (0x807C88F0) for the
    # functor.
    "src/gmk/RoomLight.cpp": re.compile(r"^static void SetAreaCloudMap\(MapArea\* area, void\* data\) \{\s*$"),
    "src/gmk/CharaLight.cpp": re.compile(r"^static void SetAreaCloudMap\(MapArea\* area, void\* data\) \{\s*$"),
}

# The effect system under atn::EffectManager. LastWorld_tools.rso has the argument types of its interface:
# nbEffGroup(const void*, int), EffectManager::GroupCheck(const void*, int) and PlayEx(const EffFile*, int, int,
# const void*, ...). The first two take the key that marks the effects of one object and is only stored and compared.
# PlayEx passes its argument unchanged to 0x8022FAC4, which stores it as the source of a Locator: a matrix, a vector or
# a node, chosen by the type (0x8022D9D8).
_EFFECT_POINTER_LINE = re.compile(
    r"^(?:.*\b(?:Locator|SetKey|IsGroup|Play|nbEffGroup|GroupCheck|SkipGroup|GroupClear|GroupSetFlag|"
    r"GroupClrFlag|GroupSetColor|GroupSetSpeed|GroupSetStepScale)\([^()]*const void\* (?:key|source),.*|"
    r"    const void\* (?:mKey|mSource);\s*|static const void\* sKey;\s*|const void\* GetKey\(\) \{\s*|"
    r"const void\* GetKey\(\);\s*)$"
)
_EFFECT_POINTER_FILES = ("include/atn/EffSystem.h", "src/atn/EffSystem.cpp")

# Virtual functions whose types a library gives.
_LIBRARY_OVERRIDE_LINES = {
    # Boost's own signature (boost/detail/sp_counted_base.hpp, slot 4 of the vtable of sp_counted_impl_p at 0x8053AC6C).
    "include/boost/detail/sp_counted_base.h": re.compile(r"^\s*virtual void\* get_deleter\("),
}

# Nintendo's Wi-Fi libraries DWC and NHTTP and the network library below them, C code of the SDK ("RVL_SDK - DWC" at
# 0x807BCDA0). Their allocators, thread function, send buffers and the user parameters of their callbacks are void*, and
# GameSpy's own headers (gp.h, gt2.h, qr2.h, sb_serverbrowsing.h) fix the types of the callbacks that DWC passes to them.
_WIFI_LIBRARY_FILES = re.compile(
    r"(?:^|/)(?:src|include)/(?:dwc/\w+|dwc_lanmatch|revoex/(?:NHTTP\w*|d_nhttp\w*|net_?\w+|md5))\.[ch]$"
)
_RE_VOID_POINTER = re.compile(r"\bvoid\s*\*")
# Doug Lea's malloc 2.8.3, public domain code (0x80229DF0-0x8022B850). void* is the type of malloc's own interface, and the
# library finds the chunks of its heap with steps on char* (chunk2mem, chunk_plus_offset).
_MALLOC_LIBRARY_FILES = re.compile(r"(?:^|/)(?:src/dlmalloc\.cpp|include/dlmalloc\.h)$")
_RE_MALLOC_POINTER = re.compile(r"\bvoid\s*\*|\(char\*\)")
# Sound archives of Nintendo's NW4R library (DVD, archive and player; game text 0x8059D7DC to 0x805A2244). Buffers and file
# data are void* in the interface of the library, as in its own headers in libs/nw4r.
_SOUND_LIBRARY_FILES = re.compile(
    r"(?:^|/)src/(?:snd/(?:Dvd)?SoundArchive|nw4r/snd/SoundArchivePlayer)\.cpp$"
)
# Single lines of them.
_WIFI_LIBRARY_LINES = {
    # The bus clock among the OS globals (OS_BUS_CLOCK of the SDK, whose header conflicts with the types of GameSpy).
    "include/dwc/dwc_nonport.h": re.compile(r"^#define DWC_BUS_CLOCK \(\*\(const u32\*\)0x800000F8\)\s*$"),
    # The length of an answer is in bytes, its values are words: the test for its end.
    "src/dwc/dwc_ranksession.c": re.compile(r"^\s*if \(\(u8\*\)&ptr\[offset \+ 5\] > \(u8\*\)buf \+ len\) \{\s*$"),
    # No arithmetic: an index passed as the user parameter, and the result of an allocator.
    "src/dwc/dwc_friend.c": re.compile(r"^\s*\(GPCallback\)DWCi_GPProfileSearchCallback, \(void\*\)stpFriendCnt->buddyUpdateIdx\);\s*$"),
    "src/revoex/NHTTP_request.c": re.compile(r"^\s*NHTTPi_memclr\(\(char\*\)request->response, sizeof\(NHTTPResponseInfo\)\);\s*$"),
}


# These fill an array of matrices, one per bone or vertex group: the count is a parameter and the loop stores to each
# element (0x80090834, 0x800908FC, 0x800909B0). Nothing is returned through the pointer.
_MATRIX_ARRAY_LINES = {
    "src/atn/Model.cpp": re.compile(
        r"^void (?:CalcPaletteRemapped|CalcPalette|BlendMatrices)"
        r"\(Matrix3x4\* out, const Matrix3x4\* .*\bint count\b"
    ),
}

# Entries of the debug menu. The names of the Add functions in LastWorld_tools.rso give the types: the callback is
# void (*)(void *, void *) and its first argument is handed on as a void* (e.g.
# AddInt__Q23atn13MindowsFolderFPCcPiiiiPFPvPv_vPv). So the functions that are passed to them have these types, too.
_MINDOWS_CALLBACK = re.compile(
    r"^(?:void \w+::|\s+static void )(?:OnProfilerTimer|OnHostUpdateTimer|OnHostPingTimer|fn_80\w{6}|OnChange\w*)\(void\* listener, void\* value\)(?:;| \{)"
)
_MINDOWS_CALLBACK_LINES = {
    "atn/MindowsCommon.h": re.compile(
        r"^(?:typedef void \(\*MindowsCallback\)\(void\* listener, void\* valuePtr\);"
        r"|\s*virtual void SetListener\(MindowsCallback callback, void\* listener\);|\s*void\* mListener;)"
    ),
    "atn/MindowsFolder.h": re.compile(r"^.*\bvoid\* listener\);"),
    "atn/MindowsCommon.cpp": re.compile(r"^.*\bMindowsCallback callback, void\* listener\) \{\s*$"),
}
_MINDOWS_CALLBACK_FILES = re.compile(
    r"/(?:atn/(?:Material|Scene|SoundManager)|BattleTask|CharaSightControl|EnvSeBase|EnvSeManager|MapTask|MP/Manager2)"
    r"\.(?:h|cpp)$"
)


def _is_matrix_array(path: Path, code: str) -> bool:
    return any(path.as_posix().endswith(file) and line.match(code) for file, line in _MATRIX_ARRAY_LINES.items())


def _is_approved_line(path: Path, code: str) -> bool:
    return any(path.as_posix().endswith(file) and line.match(code) for file, line in _APPROVED_LINES.items())


def _code_rule_text(path: Path, code: str) -> str:
    """Drop the parts of a line that are exempt from CODE_RULES."""
    if _is_approved_line(path, code):
        return ""
    if _RE_VECTOR_COPY_LINE.match(code) and path.as_posix().endswith(tuple(_VECTOR_COPY_HEADERS)):
        return ""
    if re.match(r"^\s*(?:inline\s+)?void\s*\*?\s*operator\s+(?:new|delete)\b[^{}]*[;{]?\s*$", code):
        return _RE_ALLOC_OPERATOR.sub("", code)
    for file, line in _WIFI_LIBRARY_LINES.items():
        if path.as_posix().endswith(file) and line.match(code):
            return ""
    if _WIFI_LIBRARY_FILES.search(path.as_posix()) or _SOUND_LIBRARY_FILES.search(path.as_posix()):
        return _RE_VOID_POINTER.sub("", code)
    if _MALLOC_LIBRARY_FILES.search(path.as_posix()):
        return _RE_MALLOC_POINTER.sub("", code)
    for file, line in _BYTE_STEP_LINES.items():
        if path.as_posix().endswith(file) and line.match(code):
            return ""
    for file, line in _AREA_CALLBACK_LINES.items():
        if path.as_posix().endswith(file) and line.match(code):
            return code.replace("void* data", "")
    for file, line in _MINDOWS_CALLBACK_LINES.items():
        if path.as_posix().endswith(file) and line.match(code):
            return re.sub(r"\bvoid\*", "", code)
    if _MINDOWS_CALLBACK_FILES.search(path.as_posix()) and _MINDOWS_CALLBACK.match(code):
        return re.sub(r"\bvoid\*", "", code)
    for file, line in _LIBRARY_OVERRIDE_LINES.items():
        if path.as_posix().endswith(file) and line.match(code):
            return ""
    for file, line in _RECORD_VOID_POINTERS.items():
        if path.as_posix().endswith(file) and line.match(code):
            return re.sub(r"(?:const )?void\*", "", code)
    if path.as_posix().endswith(_EFFECT_POINTER_FILES) and _EFFECT_POINTER_LINE.match(code):
        return code.replace("const void*", "", 1)
    for header, method in _RSO_VOID_POINTER_METHODS.items():
        if path.as_posix().endswith(header) and method.search(code):
            return re.sub(r"(?<=[(,])(\s*)(?:const )?void\s*\*\s*\w+", r"\1", code)
    return code


_RE_DECL_LIKE = re.compile(
    r"^\s*(?:u8|u16|u32|u64|s8|s16|s32|s64|f32|f64|int|char|short|long|"
    r"float|double|bool|unsigned|signed|const|static|struct|class|"
    r"[A-Z]\w*(?:\s*[*&])?)\s"
)
_RE_REG_NAME = re.compile(r"\br(?:3[01]|[12][0-9]|[0-9])\b")
_RE_CAST = re.compile(r"\(\s*\w+\s*\*\s*\)")
_RE_HEX_OFF = re.compile(r"\+\s*0x[0-9A-Fa-f]+")
_RE_EXTERN_C = re.compile(r'extern\s+"C"')
_RE_SELF_PARAM = re.compile(r"\*\s*self\s*(?:[,)]|$)")


def is_cpp(path: Path) -> bool:
    return path.suffix.lower() in (".cpp", ".cc", ".cxx", ".hpp", ".hh")


def _strip_line_comment(line: str) -> str:
    idx = line.find("//")
    return line if idx == -1 else line[:idx]


def _sjis_unsafe_chars(text: str) -> List[str]:
    bad: List[str] = []
    for ch in text:
        if ord(ch) > 0x7F:
            try:
                ch.encode("shift_jis")
            except UnicodeEncodeError:
                if ch not in bad:
                    bad.append(ch)
    return bad


def _added_line_numbers(old_text: Optional[str], new_text: str) -> Optional[set[int]]:
    if old_text is None:
        return None
    sm = difflib.SequenceMatcher(a=old_text.splitlines(), b=new_text.splitlines(), autojunk=False)
    added: set[int] = set()
    for tag, _a0, _a1, b0, b1 in sm.get_opcodes():
        if tag in ("insert", "replace"):
            added.update(range(b0 + 1, b1 + 1))
    return added


def lint_file(
    path: Path,
    strict: bool = False,
    old_text: Optional[str] = None,
    new_code: bool = False,
) -> List[str]:
    if not path.exists():
        return []
    text = path.read_text(encoding="utf-8", errors="replace")
    return lint_text(path, text, strict=strict, old_text=old_text, new_code=new_code)


def git_changed_cpp_files(staged: bool = False) -> List[Path]:
    cmd = ["git", "diff", "--name-only"]
    if staged:
        cmd.extend(["--cached", "--diff-filter=ACM"])
    else:
        cmd.append("HEAD")
    cmd.extend(["--", "src/", "include/"])
    r = subprocess.run(cmd, capture_output=True, encoding="utf-8", check=True)
    names = r.stdout.splitlines()
    if not staged:
        others = ["git", "ls-files", "--others", "--exclude-standard", "--", "src/", "include/"]
        names += subprocess.run(others, capture_output=True, encoding="utf-8", check=True).stdout.splitlines()
    return [Path(p) for p in names if p.endswith((".c", ".cpp", ".h", ".hpp"))]


def git_show_ref(ref: str, path: Path) -> Optional[str]:
    r = subprocess.run(
        ["git", "show", f"{ref}:{path.as_posix()}"],
        capture_output=True,
        encoding="utf-8",
        errors="replace",
    )
    return r.stdout if r.returncode == 0 else None


def lint_text(
    path: Path,
    new_text: str,
    strict: bool = False,
    old_text: Optional[str] = None,
    new_code: bool = False,
) -> List[str]:
    errors: List[str] = []
    added_lines = _added_line_numbers(old_text, new_text)
    cpp = is_cpp(path)
    is_c = path.suffix.lower() == ".c"

    in_block_comment = False
    for lineno, raw in enumerate(new_text.splitlines(), 1):
        # Track block comments across the whole file even in delta mode
        line = raw
        if in_block_comment:
            end = line.find("*/")
            if end == -1:
                line = ""
            else:
                line = line[end + 2 :]
                in_block_comment = False
        while "/*" in line:
            start = line.find("/*")
            end = line.find("*/", start + 2)
            if end == -1:
                line = line[:start]
                in_block_comment = True
                break
            line = line[:start] + line[end + 2 :]

        if added_lines is not None and lineno not in added_lines:
            continue

        allow_match = re.search(r"lint:allow\(([^)]+)\)", raw)
        allowed = set()
        if allow_match and not strict:
            allowed = {x.strip() for x in allow_match.group(1).split(",")}

        def emit(rule_id: str, msg: str) -> None:
            if rule_id not in allowed:
                errors.append(f"{path}:{lineno}: [{rule_id}] {msg}\n    {raw.strip()}")

        # SJIS safety (raw line including comments: sjiswrap rejects non-SJIS UTF-8)
        bad_sjis = _sjis_unsafe_chars(raw)
        if bad_sjis:
            emit(
                "non-sjis-char",
                f"Character(s) with no Shift-JIS encoding ({''.join(bad_sjis)}) will break mwcc/sjiswrap; use ASCII.",
            )

        for rule_id, pat, msg in RAW_RULES:
            if pat.search(raw) and not _is_approved_line(path, raw):
                emit(rule_id, msg)

        code = _strip_line_comment(line)
        if not code.strip():
            continue

        if is_c and _RE_EXTERN_C.search(code):
            emit("extern-c-in-c", '`extern "C"` is C++-only syntax and invalid in .c files.')

        if cpp and _RE_SELF_PARAM.search(code):
            emit("cpp-self-param", "C-style `* self` parameter in C++; write a real member function instead.")

        if _RE_REG_NAME.search(code) and _RE_DECL_LIKE.search(code):
            emit("register-name", "Variable named after PowerPC GPR (r0-r31); use a descriptive name.")

        # General `(T*)... + 0x...` offset arithmetic
        if _RE_CAST.search(code) and _RE_HEX_OFF.search(code):
            emit("offset-arithmetic", "Raw pointer cast + hex offset arithmetic; define struct/class fields.")

        for rule_id, pat, msg, cpp_only in CODE_RULES:
            if cpp_only and not cpp:
                continue
            if pat.search(_code_rule_text(path, code)):
                emit(rule_id, msg)
        if new_code:
            for rule_id, pat, msg in NEW_CODE_RULES:
                if rule_id == "vector-out-param" and _is_matrix_array(path, code):
                    continue
                if pat.search(code):
                    emit(rule_id, msg)

    return errors


def main() -> int:
    ap = argparse.ArgumentParser(description="Lint decompiled C/C++ files for agent code smells.")
    ap.add_argument("files", nargs="*", type=Path, help="Source/header files to check")
    ap.add_argument(
        "--git-diff",
        action="store_true",
        help="Check only added/modified lines in src/ and include/ vs git HEAD",
    )
    ap.add_argument(
        "--staged",
        action="store_true",
        help="Check only staged added/modified lines in src/ and include/ vs git HEAD (for pre-commit)",
    )
    ap.add_argument(
        "--strict",
        action="store_true",
        help="Ignore // lint:allow(...) suppressions (recommended for cheap-agent workers)",
    )
    args = ap.parse_args()

    all_errors: List[str] = []
    if args.staged:
        files = args.files if args.files else git_changed_cpp_files(staged=True)
        for f in files:
            staged_text = git_show_ref("", f)
            if staged_text is not None:
                all_errors.extend(
                    lint_text(f, staged_text, strict=args.strict, old_text=git_show_ref("HEAD", f), new_code=True)
                )
    elif args.git_diff:
        files = args.files if args.files else git_changed_cpp_files(staged=False)
        for f in files:
            all_errors.extend(lint_file(f, strict=args.strict, old_text=git_show_ref("HEAD", f), new_code=True))
    else:
        if not args.files:
            ap.error("Specify files or pass --git-diff / --staged")
        for f in args.files:
            all_errors.extend(lint_file(f, strict=args.strict))

    if all_errors:
        print(f"LINT FAILED ({len(all_errors)} violation(s)):", file=sys.stderr)
        for err in all_errors:
            print(f"  {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
