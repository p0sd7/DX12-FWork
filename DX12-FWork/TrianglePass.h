#pragma once

#include <wrl/client.h>
#include <d3d12.h>

using Microsoft::WRL::ComPtr;

class TrianglePass
{
public:
	TrianglePass() = default;
	TrianglePass(const TrianglePass&) = delete;
	TrianglePass& operator=(const TrianglePass&) = delete;

	void init(ID3D12Device* device, DXGI_FORMAT format);
	void recordCommand(ID3D12GraphicsCommandList* cmd_list, float elapsed);
private:
	ComPtr<ID3D12RootSignature> root_signature_;
	ComPtr<ID3D12PipelineState> pipeline_state_;

};
