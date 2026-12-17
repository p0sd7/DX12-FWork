#include "Renderer.h"
#include <iostream>
#include <cwchar>


namespace
{
    bool CheckDxgi(HWND hwnd, HRESULT result, const wchar_t* operation)
    {
        if (SUCCEEDED(result))
            return true;

        wchar_t message[160];
        swprintf_s(message, L"%ls failed (HRESULT 0x%08lX)", operation,
                   static_cast<unsigned long>(result));
        MessageBoxW(hwnd, message, L"DXGI initialization", MB_OK | MB_ICONERROR);
        return false;
    }

	bool enableDebugLayers()
	{
#if defined(_DEBUG)
		ComPtr<ID3D12Debug> debug;
		if (FAILED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))
		{
			return false;
		}
		debug->EnableDebugLayer();
		return true;
#else
		return false;
#endif
	}

    void check(HRESULT result, const char* operation)
    {
        if (SUCCEEDED(result)) return;
        char status[32];
        sprintf_s(status, "HRESULT 0x%08lX", static_cast<unsigned long>(result));
		throw std::runtime_error(std::string(operation) + " failed: " + status);
    }
}

void Renderer::render(float angle) {
    check(cmd_allocator_->Reset(), "CommandAllocator Reset");
	check(cmd_list_->Reset(cmd_allocator_.Get(), nullptr), "CommandList Reset");

	const UINT idx = swap_chain_->GetCurrentBackBufferIndex();
	auto rtvHandle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
	rtvHandle.ptr += idx * rtv_stride_;
	ID3D12Resource* backBuffer = buffers_[idx].Get();

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = backBuffer;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    cmd_list_->ResourceBarrier(1, &barrier);

	float clearColor[4] = {0.025f,0.035f,0.06f,1};
    cmd_list_->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);


	D3D12_VIEWPORT viewport{};
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	viewport.Width = static_cast<float>(size_.first);
	viewport.Height = static_cast<float>(size_.second);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	cmd_list_-> RSSetViewports(1, &viewport);

	D3D12_RECT scissorRect{};
	scissorRect.left = 0;
    scissorRect.right = size_.first;
    scissorRect.bottom = size_.second;
	scissorRect.top = 0;

	cmd_list_->RSSetScissorRects(1, &scissorRect);

	auto dsv = dsvHeap_->GetCPUDescriptorHandleForHeapStart();
    cmd_list_->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.f, 0, 0, nullptr);
    cmd_list_->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsv);
    cube_pass_.recordCommand(cmd_list_.Get(), angle, float(size_.first)/size_.second);



    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    cmd_list_->ResourceBarrier(1, &barrier);

    check(cmd_list_->Close(), "CommandList Close");
	ID3D12CommandList* const lists[] = { cmd_list_.Get() };
	queue_->ExecuteCommandLists(1, lists);
    
	check(swap_chain_->Present(1, 0), "Present");
	waitForGpu();
}

Renderer::~Renderer() {
	if (fence_event_) {
		CloseHandle(fence_event_);
	}
}

void Renderer::waitForGpu() {
    const UINT64 value = next_fence_value_++;
    check(queue_->Signal(fence_.Get(), value), "CommandQueue Signal");
	if (fence_->GetCompletedValue() < value) {
		check(fence_->SetEventOnCompletion(value, fence_event_), "SetEventOnCompletion");
		WaitForSingleObject(fence_event_, INFINITE);
	}
}

bool Renderer::init(HWND hwnd, UINT width, UINT height)
{
	bool debugLayersEnabled = enableDebugLayers();
	std::cout << "Debug layers " << (debugLayersEnabled ? "enabled" : "disabled") << std::endl;

    ComPtr<IDXGIFactory6> factory;
	UINT factory_flags = debugLayersEnabled ? DXGI_CREATE_FACTORY_DEBUG : 0;
    if (!CheckDxgi(hwnd, CreateDXGIFactory2(factory_flags, IID_PPV_ARGS(&factory)), L"CreateDXGIFactory2"))
        return false;

    ComPtr<IDXGIAdapter1> adapter;
    if (!CheckDxgi(hwnd, factory->EnumAdapterByGpuPreference(
            0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)),
            L"EnumAdapterByGpuPreference"))
        return false;

    DXGI_ADAPTER_DESC1 description{};
    if (!CheckDxgi(hwnd, adapter->GetDesc1(&description), L"GetDesc1"))
        return false;

    std::wcout << L"DXGI adapter: " << description.Description << std::endl;
    check(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)), "D3D12CreateDevice");

	D3D12_COMMAND_QUEUE_DESC queueDesc{};
	queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	check(device_->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue_)), "CreateCommandQueue");

    check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmd_allocator_)), "CreateCommandAllocator");
    check(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmd_allocator_.Get(), nullptr, IID_PPV_ARGS(&cmd_list_)), "CreateCommandList");
    check(cmd_list_->Close(), "Initial command list cloes()");

    check(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "Create fence");
    fence_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!fence_event_) {
        check(HRESULT_FROM_WIN32(GetLastError()), "fence CreateEventW");
    }

	DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
    swapChainDesc.Width = width;
    swapChainDesc.Height = height;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = NUM_BUFFERS;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

	ComPtr<IDXGISwapChain1> swap_chain;
    check(factory->CreateSwapChainForHwnd(queue_.Get(), hwnd, &swapChainDesc, nullptr, nullptr, &swap_chain), "CreateSwapChainForHwnd");
	check(swap_chain.As(&swap_chain_), "QueryInterface SwapChain3");

	D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
	rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvHeapDesc.NumDescriptors = NUM_BUFFERS;
	check(device_->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtv_heap_)), "CreateDescriptorHeap");
	rtv_stride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	createTargets(width, height);
    cube_pass_.init(device_.Get(), swapChainDesc.Format);
    return true;
}

void Renderer::resize(UINT width, UINT height)
{
    if (!width || !height || size_ == std::pair{width,height}) return;
    waitForGpu();
    for (auto& buffer : buffers_) buffer.Reset();
    check(swap_chain_->ResizeBuffers(NUM_BUFFERS, width, height, DXGI_FORMAT_UNKNOWN,
        DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH), "ResizeBuffers");
    createTargets(width, height);
}

void Renderer::createTargets(UINT width, UINT height)
{
    D3D12_CPU_DESCRIPTOR_HANDLE descriptorHandle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
	for (UINT i = 0; i < NUM_BUFFERS; ++i)
	{
		check(swap_chain_->GetBuffer(i, IID_PPV_ARGS(&buffers_[i])), "GetBuffer");
		device_->CreateRenderTargetView(buffers_[i].Get(), nullptr, descriptorHandle);
		descriptorHandle.ptr += rtv_stride_; // Look at the lecture how we can make this more elegant
	}

	size_ = { width, height };
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    heap.NumDescriptors = 1;
    check(device_->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&dsvHeap_)), "DSV heap");

    D3D12_HEAP_PROPERTIES props{};
    props.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = width;
    desc.Height = height;
    desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_D32_FLOAT;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = desc.Format;
    clear.DepthStencil.Depth = 1.f;
    check(device_->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear, IID_PPV_ARGS(&depth_)), "Depth buffer");
    device_->CreateDepthStencilView(depth_.Get(), nullptr, dsvHeap_->GetCPUDescriptorHandleForHeapStart());
}
