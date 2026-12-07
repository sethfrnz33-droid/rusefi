#pragma once
// Declaration-only stand-in for unused CanWrite inheritance in can.h.
// No CanWrite instance, implementation or Engine task is linked in this probe.
template<int N> class ThreadController {
public:
    virtual void ThreadTask() = 0;
};
