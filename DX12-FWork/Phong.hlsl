cbuffer Scene : register(b0)
{
    row_major float4x4 world;
    row_major float4x4 viewProjection;
    float4 eye;
    float4 light;
    float4 albedo;
};

struct VertexOutput
{
    float4 position : SV_Position;
    float3 worldPos : TEXCOORD0;
    float3 normal : NORMAL;
};

VertexOutput vs_main(float3 position : POSITION, float3 normal : NORMAL)
{
    VertexOutput v;
    float4 p = mul(float4(position, 1), world);
    v.position = mul(p, viewProjection);
    v.worldPos = p.xyz;
    // The world matrix only rotates the cube.
    v.normal = mul(normal, (float3x3)world);
    return v;
}

float4 ps_main(VertexOutput v) : SV_Target
{
    float3 N = normalize(v.normal);
    float3 L = normalize(light.xyz - v.worldPos);
    float3 V = normalize(eye.xyz - v.worldPos);
    float diffuse = saturate(dot(N, L));
    float specular = diffuse > 0 ? pow(saturate(dot(reflect(-L, N), V)), 32) : 0;
    return float4(albedo.rgb * (0.16 + 0.84 * diffuse) + 0.75 * specular, 1);
}
