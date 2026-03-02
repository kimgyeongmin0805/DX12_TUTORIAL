#include "../Common/d3dApp.h"
#include "../Common/MathHelper.h"
#include "../Common/UploadBuffer.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace DirectX::PackedVector;

struct Vertex
{
	XMFLOAT3 Pos;
	XMFLOAT4 Color;
};

struct ObjectConstants
{
	XMFLOAT4X4 WorldViewProj = MathHelper::Identity4x4();
};

class BoxApp : public D3DApp
{
public:
	// 복사, 이동을 삭제하여 인스턴트가 복사되거나 이동되는 것을 방지한다.
	// D3DApp 클래스에서 이미 삭제했지만, BoxApp 클래스에서도 명시적으로 삭제하여 그 의도를 더 명확히 한다.
	// 어떻게 보면 싱글톤 패턴과 비슷한 성격을 가진다고도 할 수 있겠다.
	BoxApp(HINSTANCE hInstance);
	BoxApp(const BoxApp& rhs) = delete;
	BoxApp& operator=(const BoxApp& rhs) = delete;
	~BoxApp();

	bool Initialize() override;

private:
	void OnResize() override;
	void Update(const GameTimer& gt) override;
	void Draw(const GameTimer& gt) override;

	void OnMouseDown(WPARAM btnState, int x, int y) override;
	void OnMouseUp(WPARAM btnState, int x, int y) override;
	void OnMouseMove(WPARAM btnState, int x, int y) override;

	void BuildDescriptorHeaps();
	void BuildConstantBuffers();
	void BuildRootSignature();
	void BuildShadersAndInputLayout();
	void BuildBoxGeometry();
	void BuildPSO();

private:
	// BuildDescriptorHeaps()
	ComPtr<ID3D12DescriptorHeap> mCbvHeap = nullptr;
	// BuildConstantBuffers()
	std::unique_ptr<UploadBuffer<ObjectConstants>> mObjectCB = nullptr;

	// BuildRootSignature()
	ComPtr<ID3D12RootSignature> mRootSignature = nullptr;

	// BuildShadersAndInputLayout()
	// Vertex Shader와 Pixel Shader의 컴파일 결과를 바이트 코드로 저장하기 위한 공간이다.
	ComPtr<ID3DBlob> mvsByteCode = nullptr;
	ComPtr<ID3DBlob> mpsByteCode = nullptr;
	std::vector<D3D12_INPUT_CLASSIFICATION> mInputLayout;
	
	// BuildBoxGeometry()
	std::unique_ptr<MeshGeometry> mBoxGeo = nullptr;

	// BuildPSO()
	ComPtr<ID3D12PipelineState> mPSO = nullptr;

private:
	XMFLOAT4X4 mWorld = MathHelper::Identity4x4();
	XMFLOAT4X4 mView = MathHelper::Identity4x4();
	XMFLOAT4X4 mProj = MathHelper::Identity4x4();

	float mTheta = 1.5f * XM_PI;
	float mPhi = XM_PIDIV4;
	float mRadius = 5.0f;

	POINT mLastMousePos;
};

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE prevInstance, PSTR cmdLine, int showCmd)
{
	// 런타임에 메모리 누스를 체크하도록 설정한다.
	// _CRTDBG_ALLOC_MEM_DF: 할당된 모든 메모리를 추적한다.
	// _CRTDBG_LEAK_CHECK_DF: 프로그램 종료 시점에 메모리 누수가 있는지 검사한다.
#if defined(DEBUG) || defined(_DEBUG)
	_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF );
#endif

	try {
		BoxApp theApp(hInstance);
		if (!theApp.Initialize())
			return 0;
		
		return theApp.Run();
	}
	catch (DxException& e) {
		MessageBox(nullptr, e.ToString().c_str(), L"HR Failed", MB_OK);
		return 0;
	}
}

// 기본 생성자만 암시적으로 호출되는 것이지, 일반 생성자는 명시적으로 부모를 호출해야 한다.
BoxApp::BoxApp(HINSTANCE hInstance) : D3DApp(hInstance)
{
}

BoxApp::~BoxApp()
{
}

bool BoxApp::Initialize() 
{
	if (!D3DApp::Initialize())
		return false;

	// Draw 함수는 프레임마다 호출되기 때문에 mDirectCmdListAlloc->Reset이 선행되어야한다.
	// 하지만 Initialize 함수는 Allocator가 생성된 이후 사용된 적이 없는 깨끗한 상태이기 때문에 굳이 Reset을 할 필요가 없다.
	ThrowIfFailed(mCommandList->Reset(mDirectCmdListAlloc.Get(), nullptr));

	// 함수 호출 순서
	// BuildDescriptorHeaps() --> BuildConstantBuffers()의 순서는 보장되어야한다.
	// BuildRootSignature() & BuildShadersAndInputLayout() --> BuildPSO()의 순서는 보장되어야한다.
	BuildDescriptorHeaps();
	BuildConstantBuffers();
	BuildRootSignature();
	BuildShadersAndInputLayout();
	BuildBoxGeometry();
	BuildPSO();

	ThrowIfFailed(mCommandList->Close());
	ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
	mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

	FlushCommandQueue();

	return true;
}

void BoxApp::OnResize()
{
	D3DApp::OnResize();

	// 윈도우 크기가 변경되었으므로 새로운 AspectRatio를 XMMatrixPerspectiveFovLH에게 다시 전달해줘야한다.
	XMMATRIX P = XMMatrixPerspectiveFovLH(XM_PIDIV4, AspectRatio(), 1.0f, 1000.0f);
	XMStoreFloat4x4(&mProj, P);
}

void BoxApp::Update(const GameTimer& gt)
{
	float x = mRadius * sinf(mPhi) * cosf(mTheta);
	float z = mRadius * sinf(mPhi) * sinf(mTheta);
	float y = mRadius * cosf(mPhi);

	XMVECTOR pos = XMVectorSet(x, y, z, 1.0f);
	XMVECTOR at = XMVectorZero();
	XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

	XMMATRIX view = XMMatrixLookAtLH(pos, at, up);
	XMStoreFloat4x4(&mView, view);

	XMMATRIX world = XMLoadFloat4x4(&mWorld);
	XMMATRIX proj = XMLoadFloat4x4(&mProj);
	XMMATRIX worldViewProj = world * view * proj;

	// DX는 열벡터에 열우선 레이아웃을 사용한다.
	// HLSL은 행벡터에 행우선 레이아웃을 사용한다.
	// 두 플랫폼의 레이아웃이 서로 다르기 때문에 Matrix를 넘겨줄 때 Transpose가 발생한다.
	// 하지만 HLSL에서도 DX의 파라미터 순서와 동일하게 맞추기 위해 DX에서 Transpose를 하여 쉐이더에게 넘겨준다.
	// HLSL은 행벡터이기 때문에 파라미터 순서가 문제가 될 수 있지만 mul 함수는 자동으로 행벡터와 열벡터를 보정해준다.
	ObjectConstants objConstants;
	XMStoreFloat4x4(&objConstants.WorldViewProj, XMMatrixTranspose(worldViewProj));
	mObjectCB->CopyData(0, objConstants);
}

//
// CMD_LIST_ALLOC RESET --> CMD_LIST RESET --> RS SET VIEWPORT & SCI_RECT --> RESOURCE_BARRIER --> CLEAR RTV & DSV --> OM_SET_RENDER_TARGETS
// SET DESCRIPTOR_HEAP --> SET ROOT_SIGNATURE --> IA VERTEX & INDEX & TOPOLOGY --> SET DESCRIPTOR_TABLE --> DRAW_INDEXED_INTANCED
// RESOURCE_BARRIER --> CMD_LIST CLOSE --> EXECUTE CMD_QUEUE --> SWAP_CHAIN::PRESENT --> CHANGE CURR_BACKBUFFER_COUNT FLUSH_COMMAND_QUEUE
//
void BoxApp::Draw(const GameTimer& gt)
{
	ThrowIfFailed(mDirectCmdListAlloc->Reset());

	// InitDirect3DApp과는 달리 두 번째 파라미터에 PSO가 추가되었다.
	ThrowIfFailed(mCommandList->Reset(mDirectCmdListAlloc.Get(), mPSO.Get()));

	mCommandList->RSSetViewports(1, &mScreenViewport);
	mCommandList->RSSetScissorRects(1, &mScissorRect);

	// InitDirect3DApp에서는 ResourceBarrier 이후에 ViewPort와 ScissorRect를 Reset 해주었지만 여기서는 그렇지 않았다.
	// RSSetViewports / RSSetScissorRects는 래스터라이저 단계의 상태 설정이고,
	// ResourceBarrier는 리소스 상태 전이이므로 서로 의존성이 없다.
	// 따라서 둘의 호출 순서는 중요하지 않으며, 각각 실제로 필요한 시점(DrawCall) 이전에만 호출되면 된다.
	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PRESENT));

	mCommandList->ClearRenderTargetView(CurrentBackBufferView(), Colors::LightSteelBlue, 0, nullptr);
	mCommandList->ClearDepthStencilView(DepthStencilView(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);

	// OMSetRenderTargets 함수도 OM 단계에 연결할 RTV와 DSV를 설정하는 것이기 때문에 Clear 함수들과 의존성 문제가 없다.
	// 하지만 가독성 부분에 있어서 이렇게 작성하는 것이 좋다.
	mCommandList->OMSetRenderTargets(1, &CurrentBackBufferView(), true, &DepthStencilView());

	// 여기부터 InitDirect3DApp과는 달리 새로 추가된 부분이다. Constant Buffer와 Root Signature, IA 관련 작업을 수행한다.
	// Descriptor Heap에 바인딩 되는 서술자는 쉐이더에서 접근할 자원들뿐이다.
	// RTV와 DSV는 OM 단계에서 직접 바인딩되므로 SetDescriptorHeaps를 통해 바인딩 하지 않는다. 정확히 말하면 바인딩 할 수 없다.
	// Vertex Buffer와 Index Buffer 또한 쉐이더에 바인딩 되는 것이 아니라 IA 단계에서 바인딩되기 때문에 Descriptor Heap에 바인딩 되지 않는다.
	// DescriptorHeap에 바인딩 할 수 있는 서술자는 CBV_SRV_UAV, SAMPLER 밖에 없다.
	ID3D12DescriptorHeap* descriptorHeaps[] = { mCbvHeap.Get() };
	mCommandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);

	mCommandList->SetGraphicsRootSignature(mRootSignature.Get());

	mCommandList->IASetVertexBuffers(0, 1, &mBoxGeo->VertexBufferView());
	mCommandList->IASetIndexBuffer(&mBoxGeo->IndexBufferView());
	mCommandList->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// Root Signature의 순서와 Descriptor Heap에 저장된 Descriptor의 순서를 맞출 필요는 없다.
	// 다만 Root Signature에 알맞는 Root Parameter를 바인딩해줘야 한다.
	mCommandList->SetGraphicsRootDescriptorTable(0, mCbvHeap->GetGPUDescriptorHandleForHeapStart());

	mCommandList->DrawIndexedInstanced(
		mBoxGeo->DrawArgs["box"].IndexCount,
		1, 0, 0, 0);

	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT));

	ThrowIfFailed(mCommandList->Close());

	ID3D12CommandList* cmdsLists[] = { mCommandList.Get() };
	mCommandQueue->ExecuteCommandLists(_countof(cmdsLists), cmdsLists);

	ThrowIfFailed(mSwapChain->Present(0, 0));
	mCurrBackBuffer = (mCurrBackBuffer + 1) % SwapChainBufferCount;

	FlushCommandQueue();
}

// 마우스가 눌렸을 때 한 번만 호출된다.
void BoxApp::OnMouseDown(WPARAM btnState, int x, int y)
{
	mLastMousePos.x = x;
	mLastMousePos.y = y;

	// SetCapture가 없는 경우: 마우스가 윈도우 밖으로 나가면 WM_MOUSEMOVE 수신을 중단하여 OnMouseMove를 호출하지 않는다.
	//		또한 윈도우 밖에서 마우스를 떼면 WM_LBUTTONUP, WM_MBUTTONUP, WM_RBUTTONUP도 수신하지 못하여 카메라를 계속 따라다니는 버그가 발생한다.
	SetCapture(mhMainWnd);
}

// 마우스를 땠을 때 한 번만 호출된다.
void BoxApp::OnMouseUp(WPARAM btnState, int x, int y)
{
	ReleaseCapture();
}

// 마우스를 이동할 때마다 호출된다.
void BoxApp::OnMouseMove(WPARAM btnState, int x, int y)
{
	if ((btnState & MK_LBUTTON) != 0)
	{
	
	}
}