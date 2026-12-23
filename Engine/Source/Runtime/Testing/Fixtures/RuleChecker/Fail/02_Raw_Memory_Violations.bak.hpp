#pragma once

class TestRawMemoryViolations
{
public:
    void ViolateRawNew()
    {
        int *a = new int(5);
        int *arr = new int[50];
        auto *obj = new TestRawMemoryViolations();
    }

    void ViolateRawDelete()
    {
        int *p = nullptr;
        delete p;
        delete[] p;
        delete this;
    }

    void ViolateCAllocations()
    {
        void *m = malloc(100);
        void *c = calloc(10, 10);
        void *r = realloc(m, 200);
        free(r);
        free(c);
    }
};
