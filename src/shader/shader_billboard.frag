#version 450
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_buffer_reference : require

struct UniformData {
    mat4 proj;
    mat4 view;
    vec3 camPosition;
    vec3 camLookDir;
    bool camOrtho;
};

struct InstanceData {
    vec3 pos;
    float size;
    uint texturesNum;
    uint textures[7];
};

layout(buffer_reference, std430, buffer_reference_align = 16) buffer UniformBuffer {
    UniformData u;
};

layout(buffer_reference, std430, buffer_reference_align = 16) buffer InstanceBuffer {
    InstanceData i[];
};

layout(push_constant) uniform PushConstants {
    UniformBuffer u;
    InstanceBuffer i;
} pc;

layout(binding = 0) uniform sampler2D textures[];

layout(location = 0) in vec2 inUV;
layout(location = 1) flat in uint inInstanceIndex;

layout(location = 0) out vec4 outColor;

void main() {
    vec4 textureColor = vec4(0.0f);
    for(uint i = 0; i < pc.i.i[inInstanceIndex].texturesNum; i++) {
        vec4 mixColor = texture(textures[pc.i.i[inInstanceIndex].textures[i]], inUV);;
        textureColor = mix(textureColor, vec4(mixColor.rgb, 1.0f), mixColor.a);
    }
    if(textureColor.a < 0.5) { discard; }
    outColor = textureColor;
}