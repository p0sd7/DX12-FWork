#include "CubePass.h"

#include <iostream>
#include <exception>

#include <d3dcompiler.h>

#include <DirectXMath.h>
#include <filesystem>
#include <vector>
#include <cstdint>
using namespace DirectX;

namespace {
struct Vertex { XMFLOAT3 position, normal; };
struct SceneConstants {
    XMFLOAT4X4 world, viewProjection;
    XMFLOAT4 eye, light, albedo;
};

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
    wchar_t exe[32768]{};
    if (!GetModuleFileNameW(nullptr, exe, 32768)) throw std::runtime_error("Missing exe path");
    auto path = std::filesystem::path(exe).parent_path() / L"Phong.hlsl";
    HRESULT res = D3DCompileFromFile(path.c_str(), nullptr, nullptr, entryPoint, target, flags, 0, &shader, &diagnostics);
	check(res, "D3DCompile", diagnostics.Get());
    if (diagnostics && diagnostics->GetBufferSize())
    {
		std::cerr << static_cast<const char*>(diagnostics->GetBufferPointer()) << std::endl;
    }
    return shader;
}
}

namespace {
void upload(ID3D12Resource* buffer, const void* data, size_t bytes)
{
    void* dst = nullptr;
    D3D12_RANGE noRead{0,0};
    check(buffer->Map(0, &noRead, &dst), "Map");
    std::memcpy(dst, data, bytes);
    buffer->Unmap(0, nullptr);
}

ComPtr<ID3D12Resource> makeBuffer(ID3D12Device* device, size_t bytes, const void* data)
{
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> buffer;
    check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer)), "Create buffer");
    if (data) upload(buffer.Get(), data, bytes);
    return buffer;
}
}

void CubePass::createGeometry(ID3D12Device* device)
{
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    // Four separate corners per face preserve sharp edges.
    auto face = [&](XMFLOAT3 n, XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 c, XMFLOAT3 d) {
        auto base = static_cast<uint16_t>(vertices.size());
        for (auto p : {a,b,c,d}) vertices.push_back({p,n});
        for (int i : {0,1,2, 0,2,3}) indices.push_back(static_cast<uint16_t>(base+i));
    };
    face({0,0,-1}, {-1,-1,-1}, {-1,1,-1}, {1,1,-1}, {1,-1,-1});
    face({0,0,1}, {1,-1,1}, {1,1,1}, {-1,1,1}, {-1,-1,1});
    face({1,0,0}, {1,-1,-1}, {1,1,-1}, {1,1,1}, {1,-1,1});
    face({-1,0,0}, {-1,-1,1}, {-1,1,1}, {-1,1,-1}, {-1,-1,-1});
    face({0,1,0}, {-1,1,-1}, {-1,1,1}, {1,1,1}, {1,1,-1});
    face({0,-1,0}, {-1,-1,1}, {-1,-1,-1}, {1,-1,-1}, {1,-1,1});

    UINT vs = UINT(vertices.size() * sizeof(Vertex));
    UINT is = UINT(indices.size() * sizeof(uint16_t));
    vertices_ = makeBuffer(device, vs, vertices.data());
    indices_ = makeBuffer(device, is, indices.data());
    vb_ = {vertices_->GetGPUVirtualAddress(), vs, sizeof(Vertex)};
    ib_ = {indices_->GetGPUVirtualAddress(), is, DXGI_FORMAT_R16_UINT};
    indexCount_ = UINT(indices.size());
    constants_ = makeBuffer(device, (sizeof(SceneConstants)+255) & ~size_t(255), nullptr);
}

void CubePass::init(ID3D12Device* device, DXGI_FORMAT format)
{
	ComPtr<ID3DBlob> vertexShader = compileShader("vs_main", "vs_5_0");
    ComPtr<ID3DBlob> pixelShader = compileShader("ps_main", "ps_5_0");

	D3D12_ROOT_PARAMETER parameter = {};
	createGeometry(device);
    parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    parameter.Descriptor.ShaderRegister = 0;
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
	D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}
    };
    psoDesc.InputLayout = {layout, 2};

	psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	psoDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	psoDesc.DepthStencilState.DepthEnable = TRUE;
    psoDesc.RasterizerState.DepthClipEnable = TRUE;
    psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	psoDesc.SampleDesc.Count = 1;
	psoDesc.SampleMask = UINT_MAX;
	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	psoDesc.NumRenderTargets = 1;
	psoDesc.RTVFormats[0] = format;

	check(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipeline_state_)), "CreateGraphicsPipelineState");
}

void CubePass::recordCommand(ID3D12GraphicsCommandList* cmd_list, float angle, float aspect)
{   
    cmd_list->SetPipelineState(pipeline_state_.Get());
	cmd_list->SetGraphicsRootSignature(root_signature_.Get());

    SceneConstants scene{};
    scene.eye = {0, 2, -5, 1};
    scene.light = {-3, 4, -3, 1};
    scene.albedo = {0.12f, 0.55f, 0.95f, 1};
    auto view = XMMatrixLookAtLH(XMLoadFloat4(&scene.eye), XMVectorZero(), XMVectorSet(0,1,0,0));
    auto projection = XMMatrixPerspectiveFovLH(XM_PIDIV4, aspect, 0.1f, 100.f);
    XMStoreFloat4x4(&scene.world, XMMatrixRotationY(angle));
    XMStoreFloat4x4(&scene.viewProjection, view * projection);
    upload(constants_.Get(), &scene, sizeof(scene));

    cmd_list->SetGraphicsRootConstantBufferView(0, constants_->GetGPUVirtualAddress());
    cmd_list->IASetVertexBuffers(0, 1, &vb_);
    cmd_list->IASetIndexBuffer(&ib_);
    cmd_list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cmd_list->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
}
