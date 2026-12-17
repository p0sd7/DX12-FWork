#ifndef RENDERER_H
#define RENDERER_H

#include <utility>
#include <windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <array>
#include "CubePass.h"

using Microsoft::WRL::ComPtr;

class Renderer {
public:
	Renderer() = default;
	~Renderer();
	Renderer(const Renderer&) = delete;

	Renderer& operator=(const Renderer&) = delete;

	bool init(HWND hwnd, UINT width, UINT height);
	void resize(UINT width, UINT height);
    void render(float angle);
	void waitForGpu();

private:
	static constexpr UINT NUM_BUFFERS = 2;

	ComPtr<ID3D12Device> device_;
	ComPtr<ID3D12CommandQueue> queue_;
	ComPtr<IDXGISwapChain3> swap_chain_;
	ComPtr<ID3D12DescriptorHeap> rtv_heap_;
	UINT rtv_stride_ = 0;
	std::array<ComPtr<ID3D12Resource>, NUM_BUFFERS> buffers_{};

	ComPtr<ID3D12DescriptorHeap> dsvHeap_;
    ComPtr<ID3D12Resource> depth_;
    void createTargets(UINT width, UINT height);
	
	std::pair<UINT, UINT> size_;

	ComPtr<ID3D12CommandAllocator> cmd_allocator_;
	ComPtr<ID3D12GraphicsCommandList> cmd_list_;
	ComPtr<ID3D12Fence> fence_;
	HANDLE fence_event_ = nullptr;
	UINT64 next_fence_value_ = 1;
	CubePass cube_pass_;
};

#endif //!RENDERER_H
