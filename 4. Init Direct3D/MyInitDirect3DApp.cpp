#include "../Common/d3dApp.h"
#include <DirectXColors.h>

using namespace DirectX;

class InitDirect3DApp : public D3DApp
{
public:
	InitDirect3DApp(HINSTANCE hInstance);
	~InitDirect3DApp();

	virtual bool Initialize() override;

private:
	virtual void OnResize() override;
	virtual void Update(const GameTimer& gt) override;
	virtual void Draw(const GameTimer& gt) override;

};

int WinMain(HINSTANCE hInstance, HINSTANCE prevInstance,
	PSTR cmdLine, int showCmd)
{
#if defined(DEBUG) | defined(_DEBUG)
	_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF );
#endif

	try {
		InitDirect3DApp theApp(hInstance);
		if (!theApp.Initialize()) {
			return 0;
		}
		return theApp.Run();
	}
	catch (DxException& e) {
		MessageBox(nullptr, e.ToString().c_str(), L"HR Failed", MB_OK);
		return 0;
	}
}

InitDirect3DApp::InitDirect3DApp(HINSTANCE hInstance)
	: D3DApp(hInstance)
{
}

InitDirect3DApp::~InitDirect3DApp()
{
}

bool InitDirect3DApp::Initialize()
{
	if (!D3DApp::Initialize()) {
		return false;
	}
	return true;
}

void InitDirect3DApp::OnResize()
{
	D3DApp::OnResize();
}

void InitDirect3DApp::Update(const GameTimer& gt)
{
}

//
// ALLOCATOR RESET --> CMD_LIST RESET --> RESOURCE_BARRIER_STATE TRANSITION --> VIEWPORT & SCISSOR_REC RESET
// --> RTV & DSV RESET --> OUTPUT_MERGER SET RENDER_TARGET --> RESOURCE_BARRIER_STATE TRANSITION
// --> CMD_LIST CLOSE --> ID3D12GraphicsCommandList to ID3D12CommandList -> COMMAND_QUEUE EXECUTE CMD_LIST
// --> SWAP_CHAIN PRESENT --> CHANGE mCurrBackBuffer_COUNT --> FlUSH COMMAND QUEUE
//
void InitDirect3DApp::Draw(const GameTimer& gt)
{
	// mCommandList에 연결하기 전에 mDirectCmdListAlloc을 리셋해야한다.
	ThrowIfFailed(mDirectCmdListAlloc->Reset());

	// mCommandList에 연결할 mDirectCmdListAlloc과 PSO를 파라미터로 준다.
	ThrowIfFailed(mCommandList->Reset(mDirectCmdListAlloc.Get(), nullptr));

	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET));

	mCommandList->RSSetViewports(1, &mScreenViewport);
	mCommandList->RSSetScissorRects(1, &mScissorRect);

	// ID3D12GraphicsCommandList::ClearRenderTargetView의 파라미터
	// (RTV_HEAP_HANDLE, COLOR, SCISSOR_REC_NUM, SCISSOR_REC_POINTER)
	mCommandList->ClearRenderTargetView(CurrentBackBufferView(), Colors::LightSteelBlue, 1, &mScissorRect);
	mCommandList->ClearDepthStencilView(DepthStencilView(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 1, &mScissorRect);

	// OMSetRenderTargets의 세 번째 파라미터 (RTsSingleHandleToDescriptorRange)
	// true  : RTV들이 같은 힙 안에 연속 배치된 경우. 시작 핸들 하나만 넘기면 D3D12가 나머지를 연속으로 읽음.
	// false : RTV들이 서로 다른 힙에 있거나 같은 힙에 있어도 비연속인 경우. 각 RTV의 핸들을 모은 배열을 직접 넘겨야 함.
	mCommandList->OMSetRenderTargets(1, &CurrentBackBufferView(), true, &DepthStencilView());

	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT));

	ThrowIfFailed(mCommandList->Close());

	// 다음 코드를 사용한 이유
	// 1. ExecuteCommandLists의 첫 번째 파라미터는 ID3D12CommandList 타입을 받는다. 하지만 포인터(*)의 포인터([])는 암묵적인 업캐스팅이 안된다. 
	// 2. ExecuteCommandLIsts의 두 번째 파라미터는 ID3D12CommandList*의 배열 타입을 원한다.
	ID3D12CommandList* cmdLists[] = { mCommandList.Get() };
	mCommandQueue->ExecuteCommandLists(_countof(cmdLists), cmdLists);

	ThrowIfFailed(mSwapChain->Present(0, 0));
	mCurrBackBuffer = (mCurrBackBuffer + 1) % SwapChainBufferCount;

	FlushCommandQueue();
}