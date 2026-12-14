#include "TrianglePass.h"

#include <iostream>
#include <exception>

#include <d3dcompiler.h>

namespace {
	const char shaderSource[] = R"(
cbuffer Time : register(b0)
{
    float time;
};

struct VertexInput
{
    uint vertexId : SV_VertexID;
};

struct VertexOutput
{
    float4 position : SV_Position;
    float3 color : COLOR;
};

VertexOutput vs_main(VertexInput input)
{
    float2 pos[3] = 
    {
        float2(0.0, 1.0),
        float2(-1.0, -1.0),
        float2(1.0, -1.0)
    };

    float3 color[3] = 
    {
        float3(1.0, 0.0, 0.0),
        float3(0.0, 1.0, 0.0),
        float3(0.0, 0.0, 1.0),
    };

    VertexOutput output;
    output.position = float4(pos[input.vertexId], 0.0, 1.0);
    output.color = color[input.vertexId];
    return output;
}

float4 ps_main(VertexOutput input) : SV_Target
{
    return float4(input.color, 1.0);
}

)";

void check(HRESULT result, const char* operation, ID3DBlob* diagnostics=nullptr)
    {
    if (SUCCEEDED(result)) return;
    char status[32];
    sprintf_s(status, "HRESULT 0x%08lX", static_cast<unsigned long>(result));
	std::string message = std::string(operation) + " failed: " + status;
    if (diagnostics)
    {
        message += "\n";
        message += static_cast<const char*>(diagnostics->GetBufferPointer());
    }
    throw std::runtime_error(message);
}

ComPtr<ID3DBlob> compileShader(const char* entryPoint, const char* target)
{
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#ifdef _DEBUG
	flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
    ComPtr<ID3DBlob> shader;
    ComPtr<ID3DBlob> diagnostics;
    HRESULT res = D3DCompile(shaderSource, std::strlen(shaderSource), "shader.hlsl", nullptr, nullptr, entryPoint, target, flags, 0, &shader, &diagnostics);
	check(res, "D3DCompile", diagnostics.Get());
    if (diagnostics && diagnostics->GetBufferSize())
    {
		std::cerr << static_cast<const char*>(diagnostics->GetBufferPointer()) << std::endl;
    }
    return shader;
}
}

void TrianglePass::init(ID3D12Device* device, DXGI_FORMAT format)
{
	ComPtr<ID3DBlob> vertexShader = compileShader("vs_main", "vs_5_0");
    ComPtr<ID3DBlob> pixelShader = compileShader("ps_main", "ps_5_0");

	D3D12_ROOT_PARAMETER parameter = {};
	parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	parameter.Constants.ShaderRegister = 0;
	parameter.Constants.RegisterSpace = 0;
	parameter.Constants.Num32BitValues = 1;
	parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc = {};
	rootSignatureDesc.NumParameters = 1;
	rootSignatureDesc.pParameters = &parameter;
	rootSignatureDesc.NumStaticSamplers = 0;
	rootSignatureDesc.pStaticSamplers = nullptr;
	rootSignatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> serizalized;
	ComPtr<ID3DBlob> errors;
	HRESULT res = D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &serizalized, &errors);
	check(res, "D3D12SerializeRootSignature", errors.Get());
	check(device->CreateRootSignature(0, serizalized->GetBufferPointer(), serizalized->GetBufferSize(), IID_PPV_ARGS(&root_signature_)), "CreateRootSignature");

	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
    psoDesc.pRootSignature = root_signature_.Get();
	psoDesc.VS = { vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };
	psoDesc.PS = { pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };
	psoDesc.InputLayout = { nullptr, 0 };

	psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	psoDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	psoDesc.DepthStencilState.DepthEnable = FALSE;
	psoDesc.SampleDesc.Count = 1;
	psoDesc.SampleMask = UINT_MAX;
	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	psoDesc.NumRenderTargets = 1;
	psoDesc.RTVFormats[0] = format;

	check(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipeline_state_)), "CreateGraphicsPipelineState");
}

void TrianglePass::recordCommand(ID3D12GraphicsCommandList* cmd_list, float elapsed)
{   
    cmd_list->SetPipelineState(pipeline_state_.Get());
	cmd_list->SetGraphicsRootSignature(root_signature_.Get());

    UINT data;
    std::memcpy(&data, &elapsed, sizeof(float));
    cmd_list->SetGraphicsRoot32BitConstant(0, data, 0);

	cmd_list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmd_list->DrawInstanced(3, 1, 0, 0);
}
