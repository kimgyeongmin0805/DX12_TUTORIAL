# DX12_TUTORIAL

Frank Luna의 "Introduction to 3D Game Programming with DirectX 12" 책을 따라가는 튜토리얼 프로젝트.

## 프로젝트 구조

```
DX12_TUTORIAL/
├── Common/                   # 공통 유틸리티 (모든 챕터에서 공유)
│   ├── d3dApp.h/cpp          # 앱 기본 클래스
│   ├── d3dUtil.h/cpp         # DX12 유틸리티 함수
│   ├── d3dx12.h              # DX12 헬퍼 헤더
│   ├── MathHelper.h/cpp      # 수학 유틸리티
│   ├── GeometryGenerator.h/cpp # 기본 도형 생성
│   ├── GameTimer.h/cpp       # 타이머
│   ├── Camera.h/cpp          # 카메라
│   ├── UploadBuffer.h        # 업로드 버퍼 템플릿
│   └── DDSTextureLoader.h/cpp # DDS 텍스처 로더
├── 4. Init Direct3D/         # Chapter 4: DX12 초기화
├── 6. Drawing in Direct3D Part I/  # Chapter 6: 기본 드로잉 (박스)
├── 7. Drawing in Direct3D Part II/ # Chapter 7: 프레임 리소스, 도형, 파도
│   ├── Shapes/
│   └── LandAndWaves/
├── 9. Texturing/             # Chapter 9: 텍스처링
│   ├── Crate/
│   ├── TexColumns/
│   └── TexWaves/
├── TEST/                     # 테스트 프로젝트
└── Textures/                 # 텍스처 리소스 (DDS 파일)
```

## 빌드 환경

- IDE: Visual Studio 2022
- 솔루션 파일: `DX12_TUTORIAL.slnx`
- 플랫폼: x64
- API: DirectX 12

## 핵심 개념 메모

### 행렬 전치 (중요!)
C++(Row-Major)에서 HLSL(Column-Major)로 행렬을 넘길 때 전치가 발생하므로,
`XMStoreFloat4x4`로 저장한 행렬을 HLSL에 넘기면 자동으로 전치되어 원래 행렬이 복원됨.
따라서 셰이더에서는 별도로 전치하지 않아도 됨.

### 공통 패턴
- 앱 클래스는 `D3DApp`을 상속받아 구현
- 각 챕터의 `My*.cpp` 파일은 튜토리얼을 따라 직접 작성한 연습 코드
- `FrameResource`: CPU/GPU 동기화를 위한 프레임별 리소스 관리
- `UploadBuffer<T>`: 상수 버퍼 업로드용 템플릿 클래스

### HLSL 셰이더
- 각 챕터의 `Shaders/` 폴더에 위치
- Chapter 6: `color.hlsl` (vertex color)
- Chapter 9: `Default.hlsl` + `LightingUtil.hlsl` (텍스처 + 조명)
