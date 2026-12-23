#pragma once
#include <cstdint>
#include <memory>

class D3D11PShader;
struct CustomMaterialRuntime;

// DE: stable slot for meshes extracted before a CustomMaterials reload.
// Surface maps use t0..2, custom maps start at t32. A frame-only PS needs no copy.
struct DE_SceneMaterial {
    static constexpr unsigned ColorSlot = 30, DepthSlot = 31, FrameSlot = 13;
    static constexpr uint8_t Color = 1, Depth = 2, Frame = 4;
    std::shared_ptr<D3D11PShader> Shader;
    uint8_t Inputs = 0;
    std::shared_ptr<CustomMaterialRuntime> Runtime;

    template<class PS>
    static uint8_t Reflect( PS& ps ) {
        const int color = ps.GetInputIndex( "DE_SceneColor" );
        const int depth = ps.GetInputIndex( "DE_SceneDepth" );
        const int frame = ps.GetInputIndex( "DE_SceneFrame" );
        if ( (color != -1 && color != int(ColorSlot)) || (depth != -1 && depth != int(DepthSlot)) ||
             (frame != -1 && frame != int(FrameSlot)) || (color == -1 && depth == -1 && frame == -1) ) return 0;
        return (color != -1 ? Color : 0) | (depth != -1 ? Depth : 0) | (frame != -1 ? Frame : 0);
    }
};
