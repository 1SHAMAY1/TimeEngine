#include "PreRequisites.h"
#include "BufferLayout.hpp"
#include "InstancingTypes.hpp"
#include "MathEngine.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TilemapComponent.hpp"

TE_TEST_CASE(Instancing, BufferLayout_InstanceDivisorAndStride)
{
    BufferLayout layout = {
        {ShaderDataType::Float3, "a_Position"},
        {ShaderDataType::Float2, "a_TexCoord"},
        {ShaderDataType::Mat4, "i_Model", false, 1},
        {ShaderDataType::Float4, "i_Color", false, 2},
    };

    const auto &elems = layout.GetElements();
    TE_CHECK_EQ(elems.Num(), 4u);
    TE_CHECK_EQ(elems[0].InstanceDivisor, 0u);
    TE_CHECK_EQ(elems[1].InstanceDivisor, 0u);
    TE_CHECK_EQ(elems[2].InstanceDivisor, 1u);
    TE_CHECK_EQ(elems[3].InstanceDivisor, 2u);

    TE_CHECK_EQ(elems[0].Offset, 0u);
    TE_CHECK_EQ(elems[1].Offset, 12u);
    TE_CHECK_EQ(elems[2].Offset, 20u);
    TE_CHECK_EQ(elems[3].Offset, 84u);
    TE_CHECK_EQ(layout.GetStride(), 100u);
}

TE_TEST_CASE(Instancing, InstancingTypes_TransformsSizesAndDirtyFlag)
{
    TE_CHECK_EQ(sizeof(InstanceTransform2D), 24u);
    TE_CHECK_EQ(sizeof(MeshInstanceData3D) % 16u, 0u);

    const float expectedRot = 0.75f;
    const TEVector expectedPos(10.0f, -4.5f, 0.25f);
    const TEVector2 expectedScale(3.0f, 2.0f);

    TEMatrix4 m = MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), expectedPos) *
                  MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), expectedRot, TEVector(0.0f, 0.0f, 1.0f)) *
                  MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(expectedScale.x, expectedScale.y, 1.0f));

    InstanceTransform2D t = InstanceTransform2D::FromMatrix(m);
    TE_CHECK(Abs(t.Position.x - expectedPos.x) < 1e-4f);
    TE_CHECK(Abs(t.Position.y - expectedPos.y) < 1e-4f);
    TE_CHECK(Abs(t.Position.z - expectedPos.z) < 1e-4f);
    TE_CHECK(Abs(t.Rotation - expectedRot) < 1e-4f);
    TE_CHECK(Abs(t.Scale.x - expectedScale.x) < 1e-4f);
    TE_CHECK(Abs(t.Scale.y - expectedScale.y) < 1e-4f);

    InstanceBufferData<QuadInstanceData2D> buf;
    TE_CHECK(buf.IsEmpty());
    TE_CHECK(buf.IsDirty());

    buf.ClearDirty();
    TE_CHECK(!buf.IsDirty());

    QuadInstanceData2D q;
    q.SetTransform(t);
    buf.Add(q);
    TE_CHECK(buf.IsDirty());
    TE_CHECK_EQ(buf.GetCount(), 1u);
    TE_CHECK_EQ(buf.GetByteSize(), TECast<uint32>(sizeof(QuadInstanceData2D)));

    buf.ClearDirty();
    buf.Clear();
    TE_CHECK(buf.IsEmpty());
    TE_CHECK(buf.IsDirty());
}

TE_TEST_CASE(Instancing, TilemapChunk_DirtyFlagOnEdit)
{
    TilemapComponent tm;
    tm.SetTile(1, 2, 5);
    const TilemapLayer *layer = tm.GetLayer(0);
    TE_CHECK(layer != nullptr);
    if (!layer)
        return;

    const TileChunk *chunk = layer->Chunks.Find(TilemapComponent::PackChunkKey(0, 0));
    TE_CHECK(chunk != nullptr);
    if (!chunk)
        return;

    TE_CHECK(chunk->bRenderDirty);
    chunk->bRenderDirty = false;
    TE_CHECK(!chunk->bRenderDirty);

    tm.SetTile(1, 2, 8);
    TE_CHECK(chunk->bRenderDirty);
}
