#pragma once
#include <cstdint>
#include "language.h"
struct ToraRow { const char *text, *name, *id; bool disabled; };
struct IToraHud {
    // Rows borrowed only during show. kind: 0 ballot, 1 nomination, 2 admin.
    virtual bool available() noexcept=0;
    virtual bool show(int slot, unsigned token, int kind, const char* title, const ToraRow* rows, int count, float seconds,tora::Lang lang) noexcept=0;
    // -1 waiting, -2 closed, -3 failed. Non-negative = original core row.
    virtual bool search(int slot,unsigned token,const char* query) noexcept=0;
    virtual void update(int slot,unsigned token,const int* votes,int n,float left) noexcept=0;
    virtual int poll(int slot,unsigned token) noexcept=0;
    virtual void close(int slot,unsigned token) noexcept=0;
};
