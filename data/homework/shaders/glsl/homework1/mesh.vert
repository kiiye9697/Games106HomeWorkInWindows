#version 450

layout (location = 0) in vec3 inPos;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec2 inUV;
layout (location = 3) in vec3 inColor;
//UPDATE: Extra glTF vertex streams used by normal mapping and skinning.
layout (location = 4) in vec4 inTangent;
layout (location = 5) in vec4 inJointIndices;
layout (location = 6) in vec4 inJointWeights;

layout (set = 0, binding = 0) uniform UBOScene
{
	mat4 projection;
	mat4 view;
	vec4 lightPos;
	vec4 viewPos;
	ivec4 applyTonemap;  // keep layout consistent with mesh.frag / C++ side
} uboScene;

//UPDATE: Joint matrices are bound even for non-skinned nodes via an identity dummy buffer.
layout(std430, set = 1, binding = 0) readonly buffer JointMatrices {
	mat4 jointMatrices[];
};

//UPDATE: Push constants carry the animated node transform and current primitive material data.
layout(push_constant) uniform PushConsts {
	mat4 model;
	vec4 baseColorFactor;
	vec4 materialFactors;
	vec4 emissiveFactor;
	vec4 textureFlags;
} primitive;

layout (location = 0) out vec3 outWorldPos;
layout (location = 1) out vec3 outNormal;
layout (location = 2) out vec2 outUV;
layout (location = 3) out vec3 outColor;
layout (location = 4) out vec4 outTangent;

void main()
{
	//UPDATE: Blend skin matrices from JOINTS_0/WEIGHTS_0; identity weights handle non-skinned meshes.
	mat4 skinMat =
		inJointWeights.x * jointMatrices[int(inJointIndices.x)] +
		inJointWeights.y * jointMatrices[int(inJointIndices.y)] +
		inJointWeights.z * jointMatrices[int(inJointIndices.z)] +
		inJointWeights.w * jointMatrices[int(inJointIndices.w)];

	mat4 model = primitive.model * skinMat;
	vec4 worldPos = model * vec4(inPos, 1.0);

	outWorldPos = worldPos.xyz;
	outNormal = normalize(transpose(inverse(mat3(model))) * inNormal);
	outTangent = vec4(normalize(mat3(model) * inTangent.xyz), inTangent.w);
	outUV = inUV;
	outColor = inColor;

	gl_Position = uboScene.projection * uboScene.view * worldPos;
}
