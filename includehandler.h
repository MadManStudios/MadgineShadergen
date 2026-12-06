#pragma once

#include <set>

extern ReleasePtr<IDxcUtils> library;

class IncludeHandler : public IDxcIncludeHandler {

	volatile std::atomic<ULONG> m_dwRef = { 0 };
public:
	ULONG STDMETHODCALLTYPE AddRef() noexcept override {

		return (ULONG)++m_dwRef;
	}
	ULONG STDMETHODCALLTYPE Release() override {

		ULONG result = (ULONG)--m_dwRef;
		if (result == 0) {
			delete this;
		}
		return result;
	}

	std::set<std::wstring> mIncludes;
	ReleasePtr<IDxcIncludeHandler> defaultIncludeHandler;

	IncludeHandler(ReleasePtr<IDxcIncludeHandler> defaultIncludeHandler) : m_dwRef(0), defaultIncludeHandler(std::move(defaultIncludeHandler)) {
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** ppvObject) override {
		if (IsEqualIID(iid, __uuidof(IDxcIncludeHandler))) {
			*(IDxcIncludeHandler**)ppvObject = this;
			AddRef();
			return S_OK;
		}

		return E_NOINTERFACE;
	}

	HRESULT STDMETHODCALLTYPE LoadSource(
		_In_ LPCWSTR pFilename,                   // Filename as written in #include statement
		_COM_Outptr_ IDxcBlob** ppIncludeSource   // Resultant source object for included file
	) override {
		HRESULT hr = defaultIncludeHandler->LoadSource(pFilename, ppIncludeSource);
		if (SUCCEEDED(hr) && ppIncludeSource && *ppIncludeSource) {
			IDxcBlob* blob = *ppIncludeSource;

			constexpr const char prefix[] = R"(
#pragma once
#ifndef __keep
	#ifdef export
		#define __keep 1
	#else
		#define __keep 0
	#endif
#endif
#if __INCLUDE_LEVEL__ == 1
#define export 
#endif
#line 1
)";

			constexpr const char suffix[] = R"(
#if __INCLUDE_LEVEL__ == 1 && __keep == 0
#undef export
#endif
)";

			std::vector<std::byte> bytes;
			bytes.resize(sizeof(prefix) + sizeof(suffix) - 2 + blob->GetBufferSize());

			std::memcpy(bytes.data(), prefix, sizeof(prefix) - 1);
			std::memcpy(bytes.data() + sizeof(prefix) - 1, blob->GetBufferPointer(), blob->GetBufferSize());
			std::memcpy(bytes.data() + sizeof(prefix) - 1 + blob->GetBufferSize(), suffix, sizeof(suffix) - 1);

			IDxcBlobEncoding* outBlob = nullptr;

			blob->Release();

			hr = library->CreateBlob(bytes.data(), bytes.size(), 0, &outBlob);
			if (FAILED(hr)) {
				std::cerr << "Warum? " << hr << std::endl;
			}

			*ppIncludeSource = outBlob;

			mIncludes.insert(pFilename);
		}
		return hr;
	}
};
