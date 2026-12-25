#pragma once

#include <windows.h>
#include <detours/detours.h>

namespace Game {
// Stage all dependent detours together. A failed attach must not leave half a patch.
class Transaction {
    LONG status = DetourTransactionBegin();
    bool active = status == NO_ERROR;
public:
    Transaction() {
        if (active) status = DetourUpdateThread(GetCurrentThread());
    }
    Transaction(const Transaction&) = delete;
    ~Transaction() {
        if (active) DetourTransactionAbort();
    }

    template<class Fn>
    void attach(Fn& original, Fn hook) {
        if (!status)
            status = DetourAttach(reinterpret_cast<PVOID*>(&original), reinterpret_cast<PVOID>(hook));
    }

    LONG commit() {
        if (status) return status;
        active = false;
        return DetourTransactionCommit();
    }
};
}
