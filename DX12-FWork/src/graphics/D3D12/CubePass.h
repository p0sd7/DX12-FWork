#pragma once

#include <wrl/client.h>
#include <d3d12.h>

using Microsoft::WRL::ComPtr;

class CubePass
{
public:
	CubePass() = default;
	CubePass(const CubePass&) = delete;
	CubePass& operator=(const CubePass&) = delete;

	void init(ID3D12Device* device, DXGI_FORMAT format);
	void recordCommand(ID3D12GraphicsCommandList* cmd_list, float angle, float aspect);
private:
    void createGeometry(ID3D12Device* device);
    ComPtr<ID3D12Resource> vertices_, indices_, constants_;
    D3D12_VERTEX_BUFFER_VIEW vb_{};
    D3D12_INDEX_BUFFER_VIEW ib_{};
    UINT indexCount_ = 0;
	ComPtr<ID3D12RootSignature> root_signature_;
	ComPtr<ID3D12PipelineState> pipeline_state_;

};

