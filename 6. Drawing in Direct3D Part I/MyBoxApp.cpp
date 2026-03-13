#include "../Common/d3dApp.h"
#include "../Common/MathHelper.h"
#include "../Common/UploadBuffer.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace DirectX::PackedVector;

struct VertexPos
{
	XMFLOAT3 Pos;
};

struct VertexColor
{
	XMFLOAT4 Color;
};

struct ObjectConstants
{
	XMFLOAT4X4 WorldViewProj = MathHelper::Identity4x4();
};

class BoxApp : public D3DApp
{
public:
	// Q: 아래와 같은 패턴은 뭐지?
	// A: 복사, 이동을 삭제하여 인스턴트가 복사되거나 이동되는 것을 방지한다.
	//    D3DApp 클래스에서 이미 삭제했지만, BoxApp 클래스에서도 명시적으로 삭제하여 그 의도를 더 명확히 한다.
	//    어떻게 보면 싱글톤 패턴과 비슷한 성격을 가진다고도 할 수 있겠다.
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
	// UploadBuffer는 매 프레임마다 값이 변하는 데이터를 담기 위한 클래스이다.
	std::unique_ptr<UploadBuffer<ObjectConstants>> mObjectCB = nullptr;

	// BuildRootSignature()
	ComPtr<ID3D12RootSignature> mRootSignature = nullptr;

	// BuildShadersAndInputLayout()
	// Vertex Shader와 Pixel Shader의 컴파일 결과를 바이트 코드로 저장하기 위한 공간이다.
	ComPtr<ID3DBlob> mvsByteCode = nullptr;
	ComPtr<ID3DBlob> mpsByteCode = nullptr;
	std::vector<D3D12_INPUT_ELEMENT_DESC> mInputLayout;

	// BuildBoxGeometry()
	std::unique_ptr<MeshGeometry> mBoxGeo = nullptr;
	// 슬롯 2개를 위한 임시로 생성한 변수이다. RenderItem에서는 index buffer만 쓰고 vertex buffer는 쓰지 않는다.
	ComPtr<ID3D12Resource> mPosVertexBufferGPU = nullptr;
	ComPtr<ID3D12Resource> mPosVertexBufferUploader = nullptr;
	ComPtr<ID3D12Resource> mColorVertexBufferGPU = nullptr;
	ComPtr<ID3D12Resource> mColorVertexBufferUploader = nullptr;
	D3D12_VERTEX_BUFFER_VIEW mPosVBView{};
	D3D12_VERTEX_BUFFER_VIEW mColorVBView{};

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
	// Q: 아래 매크로는 무엇이냐?
	// A: 런타임에 메모리 누스를 체크하도록 설정한다.
	//    _CRTDBG_ALLOC_MEM_DF: 할당된 모든 메모리를 추적한다.
	//    _CRTDBG_LEAK_CHECK_DF: 프로그램 종료 시점에 메모리 누수가 있는지 검사한다.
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

// Q: 부모의 일반 생성자를 저렇게 명시적으로 호출해야 할까?
// A: 기본 생성자만 암시적으로 호출되는 것이지, 일반 생성자는 명시적으로 부모를 호출해야 한다.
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

	// Q: Draw 메서드와는 달리 mDirectCmdListAlloc->Reset이 없는 이유
	// A: Draw 함수는 프레임마다 호출되기 때문에 mDirectCmdListAlloc->Reset이 선행되어야한다.
	//    하지만 Initialize 함수는 Allocator가 생성된 이후 사용된 적이 없는 깨끗한 상태이기 때문에 굳이 Reset을 할 필요가 없다.
	// Q: 그럼 cmd list는 왜 reset해?
	// A: 그건 D3DApp의 CreateCommandList 메서드에서 cmd list를 만들고 close()를 했기 때문이다.
	//    close 상태에서 cmd list에 쓸 수 없기 때문에 Reset 메서드를 통해 cmd list에 쓸 수 있도록 상태를 변경한다.
	ThrowIfFailed(mCommandList->Reset(mDirectCmdListAlloc.Get(), nullptr));

	// Q: 함수 호출 순서를 항상 저렇게 지켜야 하나?
	// A: BuildDescriptorHeaps() --> BuildConstantBuffers()의 순서는 보장되어야한다.
	//    BuildRootSignature() & BuildShadersAndInputLayout() --> BuildPSO()의 순서는 보장되어야한다.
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
	// 구 좌표계 기준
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

	// Q: 열벡터? 행벡터? 열우선? 행우선? ㅈㄴ 헷갈려!
	// A: DX는 열벡터에 열우선 레이아웃을 사용한다. HLSL은 행벡터에 행우선 레이아웃을 사용한다.
	//    두 플랫폼의 레이아웃이 서로 다르기 때문에 Matrix를 넘겨줄 때 Transpose가 발생한다.
	//    하지만 HLSL에서도 DX의 파라미터 순서와 동일하게 맞추기 위해 DX에서 Transpose를 하여 쉐이더에게 넘겨준다.
	//    결론은 둘 다 둘 다 행벡터 연산 기준으로 행렬을 만들고 계산하면 된다.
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
	// RSSetViewports / RSSetScissorRects는 래스터라이저 단계의 상태 설정이고,ResourceBarrier는 리소스 상태 전이이므로 서로 의존성이 없다.
	// 따라서 둘의 호출 순서는 중요하지 않다.
	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET));

	// 이 부분은 리소스 상태를 변경한 후 호출 가능하다. 왜냐하면 clear(= 초기화값으로 쓰기) 해야하기 때문이다.
	mCommandList->ClearRenderTargetView(CurrentBackBufferView(), Colors::LightSteelBlue, 0, nullptr);
	mCommandList->ClearDepthStencilView(DepthStencilView(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);

	// OMSetRenderTargets 함수도 OM 단계에 연결할 RTV와 DSV를 설정하는 것이기 때문에 Clear 함수들과 의존성 문제가 없다.
	// 하지만 순서상 이렇게 하는 것이 가독성 부분에 있어서 이렇게 작성하는 것이 좋다.
	mCommandList->OMSetRenderTargets(1, &CurrentBackBufferView(), true, &DepthStencilView());

	// Q: Descriptor Heap에 들어가는 서술자는 무엇이 있을까?
	// A: Descriptor Heap에 바인딩 되는 서술자는 쉐이더에서 접근할 자원들뿐이다. SHADER_VISIBLE 옵션이 있는 것들. GPU ADDRESS가 있는 것들.
	//    RTV와 DSV는 OM에 직접 바인딩되므로 SetDescriptorHeaps를 통해 바인딩 하지 않는다. 쉐이더에서 접근할 일도 없다.
	//    Vertex Buffer와 Index Buffer 또한 VS에 바인딩 되는 것이 아니라 IA에서 바인딩되기 때문에 Descriptor Heap에 바인딩 되지 않는다.
	//    DescriptorHeap에 바인딩 할 수 있는 서술자는 CBV_SRV_UAV, SAMPLER 밖에 없다.
	ID3D12DescriptorHeap* descriptorHeaps[] = { mCbvHeap.Get() };
	mCommandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);

	mCommandList->SetGraphicsRootSignature(mRootSignature.Get());

	// Root Signature의 순서와 Descriptor Heap에 저장된 Descriptor의 순서를 맞출 필요는 없다.
	// 다만 Root Signature에 알맞는 Root Parameter(서술자테이블, 루트 서술자, 루트 상수)를 바인딩하면 된다.
	mCommandList->SetGraphicsRootDescriptorTable(0, mCbvHeap->GetGPUDescriptorHandleForHeapStart());

	// Vertex와 Index는 IA에 바인딩한다.
	// D3D12_VERTEX_BUFFER_VIEW vbViews[] = { mPosVBView, mColorVBView };
	// mCommandList->IASetVertexBuffers(0, _countof(vbViews), vbViews);
	mCommandList->IASetVertexBuffers(0, 1, &mPosVBView);
	mCommandList->IASetVertexBuffers(1, 1,  &mColorVBView);

	mCommandList->IASetIndexBuffer(&mBoxGeo->IndexBufferView());
	mCommandList->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	mCommandList->DrawIndexedInstanced(
		mBoxGeo->DrawArgs["box"].IndexCount,
		1, 0, 0, 0);

	mCommandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(CurrentBackBuffer(),
		D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT));

	ThrowIfFailed(mCommandList->Close());

	// cmd list는 cmd queue에 바인딩 하는 것을 주의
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

	// Q: SetCapture 메서드란?
	// A: 마우스가 윈도우 밖으로 나가면 WM_MOUSEMOVE 수신을 중단하여 OnMouseMove를 호출하지 않는다.
	//    또한 윈도우 밖에서 마우스를 떼면 WM_LBUTTONUP, WM_MBUTTONUP, WM_RBUTTONUP도 수신하지 못하여 카메라를 계속 따라다니는 버그가 발생한다.
	//    윈도우 밖에서도 신호를 수신할 수 있도록 하는 것이 이 함수이다.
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
		float dx = XMConvertToRadians(0.25f * static_cast<float>(x - mLastMousePos.x));
		float dy = XMConvertToRadians(0.25f * static_cast<float>(y - mLastMousePos.y));

		//std::string msg = std::string("dx: ") + std::to_string(dx) + ", dy: " + std::to_string(dy) + "\n";
		//OutputDebugStringA(msg.c_str());

		mTheta += dx;
		mPhi += dy;

		// 구 좌표계이기 때문에 mPhi의 범위는 (0, pi)가 된다.
		mPhi = MathHelper::Clamp(mPhi, 0.1f, MathHelper::Pi - 0.1f);
	}
	else if ((btnState & MK_RBUTTON) != 0)
	{
		float dx = 0.005f * static_cast<float>(x - mLastMousePos.x);
		float dy = 0.005f * static_cast<float>(y - mLastMousePos.y);

		mRadius += dx - dy;

		mRadius = MathHelper::Clamp(mRadius, 3.0f, 15.0f);
	}

	mLastMousePos.x = x;
	mLastMousePos.y = y;
}

void BoxApp::BuildDescriptorHeaps()
{
	D3D12_DESCRIPTOR_HEAP_DESC cbvHeapDesc;
	cbvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	cbvHeapDesc.NumDescriptors = 1;
	cbvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
	cbvHeapDesc.NodeMask = 0;	// GPU 노드 마스크로 GPU 1개를 사용할 때는 0 또는 1을 사용하면 된다.

	ThrowIfFailed(md3dDevice->CreateDescriptorHeap(&cbvHeapDesc,
		IID_PPV_ARGS(&mCbvHeap)));
}

void BoxApp::BuildConstantBuffers()
{
	// Q: CB를 Upload Buffer에 생성한다. CB인데 왜 Uplead Buffer에 저장하지?
	// A: 한 프레임에 대해서 Constant한 것이지, 매 프레임마다 값이 바뀔 수 있기 때문에 Upload Buffer에 저장되어야한다.
	mObjectCB = std::make_unique<UploadBuffer<ObjectConstants>>(md3dDevice.Get(), 1, true);

	// CB의 크기는 256bytes의 배수여야 한다. HW는 CB Data를 n * 256의 offset에서만 볼 수 있기 때문이다.
	UINT objCBByteSize = d3dUtil::CalcConstantBufferByteSize(sizeof(ObjectConstants));

	// Q: 왜 Resource에는 GetCPUVirtualAddress() 메서드가 없지?
	// A: GPU는 레더링 중에 항상 리소스에 접근해야 하므로 고정된 주소가 필요하다.
	//    하지만 CPU는 리소스에 간헐적으로 데이터를 쓸 때만 접근하므로, 필요할 때 Map으로 임시 포인터를 받고 끝나면 UnMap으로 반납한다.
	D3D12_GPU_VIRTUAL_ADDRESS cbAddress = mObjectCB->Resource()->GetGPUVirtualAddress();

	int boxCBIndex = 0;
	cbAddress += boxCBIndex * objCBByteSize;

	D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc;
	cbvDesc.BufferLocation = cbAddress;
	cbvDesc.SizeInBytes = objCBByteSize;

	// Q: 어떨 때 CPU 주소이고 GPU 주소지?
	// A: CBV를 Heap에 생성하는 것은 CPU가 하는 일이니까 GetCPUDescriptorHandleForHeapStart()를 사용한다.
	//    반면 cmd list에 바인딩 할 때는 GPU가 할 일을 바인딩하는 것이기 때문에 GPU의 주소를 사용한다.
	//    하지만 cmd list에 바인딩한다고 다 GPU 주소를 쓰는 것은 아닌데, RTV와 DSV는 항상 CPU 주소를 사용한다.
	md3dDevice->CreateConstantBufferView(&cbvDesc,
		mCbvHeap->GetCPUDescriptorHandleForHeapStart());
}

void BoxApp::BuildRootSignature()
{
	CD3DX12_ROOT_PARAMETER slotRootParameter[1];

	// Q: Range는 뭐고 Table은 뭐지?
	// A: DESCRIPTOR_RANGE는 같은 타입의 연속된 서술자의 개수와 번호를 설정하는 구조체이다.
	//    DESCRIPTOR_TABLE은 서로 다른 타입의 DESCRIPTOR_RANGE를 모아놓은 것이다.
	CD3DX12_DESCRIPTOR_RANGE cbvTable;
	cbvTable.Init(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 1, 0);
	slotRootParameter[0].InitAsDescriptorTable(1, &cbvTable);

	CD3DX12_ROOT_SIGNATURE_DESC rootSigDesc(1, slotRootParameter, 0, nullptr,
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

	// Q: GetAddressOf 메서드를 사용하는 이유
	// A: Get 메서드는 객체를 수정할 수는 있지만, 객체 자체를 생성해서 돌려줄 수는 없다.
	//    GetAddressOf 메서드를 파라미터로 받는 메서드 입장에서는 새로운 객체를 생성하고 그 객체의 포인터를 파라미터에 저장하면 된다.
	ComPtr<ID3DBlob> serializedRootSig = nullptr;
	ComPtr<ID3DBlob> errorBlob = nullptr;

	// 여기서 RootSignature를 직렬화
	HRESULT hr = D3D12SerializeRootSignature(&rootSigDesc, D3D_ROOT_SIGNATURE_VERSION_1,
		serializedRootSig.GetAddressOf(), errorBlob.GetAddressOf());

	// 오류 있는지 검사
	if (errorBlob != nullptr)
	{
		OutputDebugStringA((char*)errorBlob->GetBufferPointer());
	}
	ThrowIfFailed(hr);

	// 오류 없으면 RootSignature 생성
	ThrowIfFailed(md3dDevice->CreateRootSignature(
		0,
		serializedRootSig->GetBufferPointer(),
		serializedRootSig->GetBufferSize(),
		IID_PPV_ARGS(&mRootSignature)));
}

void BoxApp::BuildShadersAndInputLayout()
{
	HRESULT hr = S_OK;

	mvsByteCode = d3dUtil::CompileShader(L"Shaders\\color.hlsl", nullptr, "VS", "vs_5_0");
	mpsByteCode = d3dUtil::CompileShader(L"Shaders\\color.hlsl", nullptr, "PS", "ps_5_0");

	mInputLayout =
	{
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
	};
}

void BoxApp::BuildBoxGeometry()
{
	std::array<VertexPos, 8> positions =
	{
		VertexPos{ XMFLOAT3(-1.0f, -1.0f, -1.0f) },
		VertexPos{ XMFLOAT3(-1.0f, +1.0f, -1.0f) },
		VertexPos{ XMFLOAT3(+1.0f, +1.0f, -1.0f) },
		VertexPos{ XMFLOAT3(+1.0f, -1.0f, -1.0f) },
		VertexPos{ XMFLOAT3(-1.0f, -1.0f, +1.0f) },
		VertexPos{ XMFLOAT3(-1.0f, +1.0f, +1.0f) },
		VertexPos{ XMFLOAT3(+1.0f, +1.0f, +1.0f) },
		VertexPos{ XMFLOAT3(+1.0f, -1.0f, +1.0f) }
	};

	std::array<VertexColor, 8> colors =
	{
		VertexColor{ XMFLOAT4(Colors::White) },
		VertexColor{ XMFLOAT4(Colors::Black) },
		VertexColor{ XMFLOAT4(Colors::Red) },
		VertexColor{ XMFLOAT4(Colors::Green) },
		VertexColor{ XMFLOAT4(Colors::Blue) },
		VertexColor{ XMFLOAT4(Colors::Yellow) },
		VertexColor{ XMFLOAT4(Colors::Cyan) },
		VertexColor{ XMFLOAT4(Colors::Magenta) }
	};

	// Q: 인덱스도 별로 없는데 uint8_t 쓰면 안되나?
	// A: uint8_t는 DX12에서 지원을 안한다. uint16_t와 uint32_t만 지원한다.
	std::array<std::uint16_t, 36> indices =
	{
		// front face
		0, 1, 2,
		0, 2, 3,

		// back face
		4, 6, 5,
		4, 7, 6,

		// left face
		4, 5, 1,
		4, 1, 0,

		// right face
		3, 2, 6,
		3, 6, 7,

		// top face
		1, 5, 6,
		1, 6, 2,

		// bottom face
		4, 0, 3,
		4, 3, 7
	};

	// Q: 왜 UINT로 캐스팅할까?
	// A: UINT에서 size_t로 변환하는 것은 32bit에서 64bit로의 변환이기 때문에 암시적 변환이 가능하다.
	//    하지만 size_t에서 UINT로의 변환은 축소 변환이기 때문에 명시적으로 변환해줘야한다.
	//    앞으로도 UINT 타입의 파라미터를 받는 일이 많기 때문에 미리 변환한 것이다.
	const UINT posVbByteSize = (UINT)positions.size() * sizeof(VertexPos);
	const UINT colorVbByteSize = (UINT)colors.size() * sizeof(VertexColor);
	const UINT ibByteSize = (UINT)indices.size() * sizeof(std::uint16_t);

	mBoxGeo = std::make_unique<MeshGeometry>();
	mBoxGeo->Name = "boxGeo";

	// Q: 왜 GetAddressOf 메서드 대신 &를 썼지?
	// A: 지금은 VertexBufferCPU가 nullptr이기 때문에 동작은 똑같다. 하지만 만약 객체가 있는 상태였다면
	//    & 연산자는 객체를 해제하고 새로운 객체를 저장한다. 하지만 GetAddressOf는 객체를 해제하지 않아 메모리 누수가 발생한다.
	//    즉 GetAddressOf는 nullptr에 값을 쓰거나 기존 값을 읽을 때 사용한다.
	// Q: Get 메서드와 GetAddressOf 메서드의 용도
	// A: Get은 객체의 내용을 바꿀 때 사용하고, GetAddressOf는 객체 자체르 바꿀 때 사용한다라고 생각하면 편하다.
	ThrowIfFailed(D3DCreateBlob(ibByteSize, &mBoxGeo->IndexBufferCPU));
	CopyMemory(mBoxGeo->IndexBufferCPU->GetBufferPointer(), indices.data(), ibByteSize);

	mPosVertexBufferGPU = d3dUtil::CreateDefaultBuffer(md3dDevice.Get(),
		mCommandList.Get(), positions.data(), posVbByteSize, mPosVertexBufferUploader);
	mColorVertexBufferGPU = d3dUtil::CreateDefaultBuffer(md3dDevice.Get(),
		mCommandList.Get(), colors.data(), colorVbByteSize, mColorVertexBufferUploader);
	mBoxGeo->IndexBufferGPU = d3dUtil::CreateDefaultBuffer(md3dDevice.Get(),
		mCommandList.Get(), indices.data(), ibByteSize, mBoxGeo->IndexBufferUploader);

	mPosVBView.BufferLocation = mPosVertexBufferGPU->GetGPUVirtualAddress();
	mPosVBView.StrideInBytes = sizeof(VertexPos);
	mPosVBView.SizeInBytes = posVbByteSize;

	mColorVBView.BufferLocation = mColorVertexBufferGPU->GetGPUVirtualAddress();
	mColorVBView.StrideInBytes = sizeof(VertexColor);
	mColorVBView.SizeInBytes = colorVbByteSize;

	mBoxGeo->VertexByteStride = 0;
	mBoxGeo->VertexBufferByteSize = 0;
	mBoxGeo->IndexFormat = DXGI_FORMAT_R16_UINT;
	mBoxGeo->IndexBufferByteSize = ibByteSize;

	SubmeshGeometry submesh;
	submesh.IndexCount = (UINT)indices.size();
	submesh.StartIndexLocation = 0;
	submesh.BaseVertexLocation = 0;

	mBoxGeo->DrawArgs["box"] = submesh;
}

void BoxApp::BuildPSO()
{
	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc;
	ZeroMemory(&psoDesc, sizeof(D3D12_GRAPHICS_PIPELINE_STATE_DESC));
	psoDesc.pRootSignature = mRootSignature.Get();
	psoDesc.VS =
	{
		mvsByteCode->GetBufferPointer(),
		mvsByteCode->GetBufferSize()
	};
	psoDesc.PS =
	{
		mpsByteCode->GetBufferPointer(),
		mpsByteCode->GetBufferSize()
	};
	psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	psoDesc.SampleMask = UINT_MAX;
	psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	psoDesc.InputLayout = { mInputLayout.data(), (UINT)mInputLayout.size() };
	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	psoDesc.NumRenderTargets = 1;
	psoDesc.RTVFormats[0] = mBackBufferFormat;
	psoDesc.DSVFormat = mDepthStencilFormat;
	psoDesc.SampleDesc.Count = m4xMsaaState ? 4 : 1;
	psoDesc.SampleDesc.Quality = m4xMsaaState ? (m4xMsaaQuality - 1) : 0;
	ThrowIfFailed(md3dDevice->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&mPSO)));
}