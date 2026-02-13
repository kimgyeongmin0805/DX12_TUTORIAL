#ifndef UNICODE
#define UNICODE
#endif

#include <Windows.h>

//#include <DirectXMath.h>
//#include <DirectXPackedVector.h>
////#include <iostream>
//
//using namespace std;
//using namespace DirectX;
//using namespace DirectX::PackedVector;
//
//ostream& XM_CALLCONV operator<<(ostream& os, FXMVECTOR v) {
//	XMFLOAT4 f4;
//	XMStoreFloat4(&f4, v);
//	os << "(" << f4.x << ", " << f4.y << ", " << f4.z << ", " << f4.w << ")";
//	return os;
//}
//
//ostream& XM_CALLCONV operator<<(ostream& os, FXMMATRIX m) {
//	for (int i = 0; i < 4; ++i) {
//		os << XMVectorGetX(m.r[i]) << "\t";
//		os << XMVectorGetY(m.r[i]) << "\t";
//		os << XMVectorGetZ(m.r[i]) << "\t";
//		os << XMVectorGetW(m.r[i]);
//		os << endl;
//	}
//	return os;
//}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
	
	const wchar_t CLASS_NAME[] = L"Sample Window Class";

	WNDCLASS wc = {};

	wc.lpfnWndProc = WindowProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = CLASS_NAME;

	RegisterClass(&wc);

	HWND hwnd = CreateWindowEx(
		0,									// Optional window styles.
		CLASS_NAME,							// Window class
		L"Learn to Program Windows",		// Window text
		WS_OVERLAPPEDWINDOW,				// Window style

		// Size and position
		CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,

		NULL,								// Parent window
		NULL,								// Menu
		hInstance,							// Instance handle
		NULL								// Additional application data
	);

	if (hwnd == NULL) {
		return 0;
	}

	ShowWindow(hwnd, nCmdShow);
	
	// Run the message loop.

	MSG msg = { };
	while (GetMessage(&msg, NULL, 0, 0) > 0)
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	return 0;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
	case WM_DESTROY:
		PostQuitMessage(0);
		OutputDebugStringW(L"============ MY OUTPUT ============\nDESTROY\n===================================\n");
		return 0;

	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);

		// All painting occurs here, between BeginPaint and EndPaint.

		FillRect(hdc, &ps.rcPaint, (HBRUSH)(COLOR_WINDOW + 1));
		EndPaint(hwnd, &ps);

		OutputDebugStringW(L"============ MY OUTPUT ============\nRESIZE\n===================================\n");

		return 0;
	}
	case WM_CLOSE:
		if (MessageBox(hwnd, L"Really quit?", L"My application", MB_OKCANCEL) == IDOK)
		{
			DestroyWindow(hwnd);
			OutputDebugStringW(L"============ MY OUTPUT ============\nYES\n===================================\n");
		}
		else {
			OutputDebugStringW(L"============ MY OUTPUT ============\nCANCEL\n===================================\n");
		}
		return 0;
	}
	return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

//int main() {
//	cout.setf(ios_base::boolalpha);
//
//
//	// SSE2를 지원하는지 확인한다.
//	if (!XMVerifyCPUSupport()) {
//		cout << "DirectXMath: SSE2 not supported!" << endl;
//		return -1;
//	}
//
//
//	// function
//	XMVECTOR p = XMVectorZero();						// 0으로 채움
//	XMVECTOR q = XMVectorSplatOne();					// 1로 채움
//	XMVECTOR u = XMVectorSet(1.0f, 2.0f, 3.0f, 0.0f);	// x, y, z, w를 저장
//	XMVECTOR v = XMVectorReplicate(-2.0f);				// value로 채움
//	XMVECTOR w = XMVectorSplatZ(u);						// vector의 z값으로 채움
//
//	cout << "p: " << p << endl;
//	cout << "q: " << q << endl;
//	cout << "u: " << u << endl;
//	cout << "v: " << v << endl;
//	cout << "w: " << w << endl;
//	
//
//	// calculation
//	XMVECTOR a = XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
//	XMVECTOR b = XMVectorSet(1.0f, 2.0f, 3.0f, 0.0f);
//	XMVECTOR c = XMVectorSet(-2.0f, 1.0f, -3.0f, 0.0f);
//	XMVECTOR d = XMVectorSet(0.707f, 0.707f, 0.0f, 0.0f);
//
//	XMVECTOR add = b + c;
//	XMVECTOR sub = b - c;
//	XMVECTOR mul = 10.0f * b;
//	float abs = XMVectorGetX(XMVector3Length(b));
//	XMVECTOR norm = XMVector3Normalize(b);
//	XMVECTOR dot = XMVector3Dot(b, c);
//	XMVECTOR cross = XMVector3Cross(b, c);
//	
//
//	// parallel & perpendicular
//	XMVECTOR projW;
//	XMVECTOR perpW;
//	XMVector3ComponentsFromNormal(&projW, &perpW, d, a);
//	// "projW + perpW"는 d와 같아야한다.
//	bool equal = XMVector3Equal(projW + perpW, d) != 0;
//	bool notEqual = XMVector3NotEqual(projW + perpW, d) != 0;
//	// projW와 perpW의 사이각은 반드시 90도이어야 한다.
//	XMVECTOR angleVec = XMVector3AngleBetweenVectors(projW, perpW);
//	float angleRadians = XMVectorGetX(angleVec);
//	float angleDegrees = XMConvertToDegrees(angleRadians);
//
//	cout << "a									= " << a << endl;
//	cout << "b									= " << b << endl;
//	cout << "c									= " << c << endl;
//	cout << "d									= " << d << endl;
//	cout << "add									= " << add << endl;
//	cout << "sub									= " << sub << endl;
//	cout << "mul									= " << mul << endl;
//	cout << "abs									= " << abs << endl;
//	cout << "norm									= " << norm << endl;
//	cout << "dot									= " << dot << endl;
//	cout << "cross									= " << cross << endl;
//	cout << "projW									= " << projW << endl;
//	cout << "perpW									= " << perpW << endl;
//	cout << "projW + perpW == d							= " << equal << endl;
//	cout << "projW + perpW != d							= " << notEqual << endl;
//	cout << "angle									= " << angleDegrees << endl;
//
//
//	// matrix
//	XMMATRIX A(1.0f, 0.0f, 0.0f, 0.0f,
//		0.0f, 2.0f, 0.0f, 0.0f,
//		0.0f, 0.0f, 4.0f, 0.0f,
//		1.0f, 2.0f, 3.0f, 1.0f);
//
//	XMMATRIX B = XMMatrixIdentity();
//	XMMATRIX C = A * B;
//	XMMATRIX D = XMMatrixTranspose(A);
//	XMVECTOR det1 = XMMatrixDeterminant(A);		// 직접 계산한 determinant
//	XMVECTOR det2;								// XMMatrixInverse를 통해서 제공된 determinant
//	XMMATRIX E = XMMatrixInverse(&det2, A);
//	XMMATRIX F = A * E;
//
//	cout << "A = " << endl << A << endl;
//	cout << "B = " << endl << B << endl;
//	cout << "C = " << endl << C << endl;
//	cout << "D = " << endl << D << endl;
//	cout << "det1 = " << det1 << endl;
//	cout << "det2 = " << det2 << endl;
//	cout << "E = " << endl << E << endl;
//	cout << "F = " << endl << F << endl;
//
//	return 0;
//}
