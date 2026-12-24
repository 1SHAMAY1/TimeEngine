#pragma once

#include "PreRequisites.h"
#include "BufferLayout.hpp"

class TE_API VertexBuffer
{
public:
    static TERef<VertexBuffer> Create(uint32_t size);
    static TERef<VertexBuffer> Create(float *vertices, uint32_t size);

    virtual ~VertexBuffer() = default;
    virtual void Bind() const = 0;
    virtual void Unbind() const = 0;
    virtual void SetData(const void *data, uint32_t size) = 0;
    virtual void SetData(float *vertices, uint32_t size) const
    {
        const_cast<VertexBuffer *>(this)->SetData((const void *)vertices, size);
    }

    virtual const BufferLayout &GetLayout() const = 0;
    virtual void SetLayout(const BufferLayout &layout) = 0;
};
