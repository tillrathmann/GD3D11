#pragma once

#include <string>
#include <string_view>
#include <vector>

struct CustomMaterialDefinition {
    std::string name;
    std::string vertexShader;
    std::string pixelShader;
    std::vector<float> pixelShaderParameters;
    std::vector<std::string> textures;
    bool DE_Scene = false; // Opt into the late pass with "scene_sampling": true (legacy "scene").
};

/** Parses the CustomMaterials.json format we (Ragnarok Entertainment / Diccuric) defined in our
    CustomMaterials prototype that was based on the https://github.com/SaiyansKing/GD3D11 renderer
    (base: 38a1333 2025-07-23).
    We utilized https://github.com/jorgen/json_struct/blob/master/include/json_struct/json_struct.h
    (799430a 2025-10-07) there for parsing (in relaxed JSON mode). */
bool LoadCustomMaterialDefinitions( const std::string& path,
    std::vector<CustomMaterialDefinition>& definitions, std::string& error );

/** Material names in ZenGin are case-insensitive ASCII identifiers. */
std::string NormalizeCustomMaterialName( std::string_view name );
