#pragma once

#include "global.h"
#include "app.h"
#include "ui/functions.h"




//
//Secondary API

namespace Reflex::Bootstrap
{

	template <class APP, class ... VARGS> [[nodiscard]] inline Unretained <Global> StartApp(System::App::Configuration & config, CString::View vendor, CString::View product, Key32 resources_subdomain, const char * entry, VARGS && ... vargs);

	template <class APP, class ... VARGS> [[nodiscard]] inline Unretained <Global> StartApp(System::App::Configuration & config, CString::View vendor, CString::View product, ArrayView <Pair <Key32, WString::View>> resource_paths, const char * entry, VARGS && ... vargs);

	template <class APP, class ... VARGS> [[nodiscard]] inline Unretained <Global> StartApp(System::App::Configuration & config, ArrayView <CString::View> cmdline, CString::View vendor, CString::View product, Key32 resources_subdomain, const char * entry, VARGS && ... vargs);

	template <class APP, class ... VARGS> [[nodiscard]] inline Unretained <Global> StartApp(System::App::Configuration & config, ArrayView <CString::View> cmdline, CString::View vendor, CString::View product, ArrayView <Pair <Key32, WString::View>> resource_paths, const char * entry, VARGS && ... vargs);

	template <class APP, class VIEW> inline void PublishAppView(System::App::Configuration & config);

}




//
//impl

REFLEX_NS(Reflex::Bootstrap::Detail)

inline Unretained <App> Initialise(App & client)
{
	auto session = client.session;

	if (auto chunk = Data::GetBinary(global->prefs, client.magic))
	{
		session->Deserialize(chunk);
	}
	else
	{
		session->Reset();
	}

	return client;
}

REFLEX_END

template <class APP, class ... VARGS> inline Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::StartApp(System::App::Configuration & config, CString::View vendor, CString::View product, Key32 resources_subdomain, const char * entry, VARGS && ... vargs)
{
	return StartApp<APP>(config, {}, vendor, product, resources_subdomain, entry, std::forward<VARGS>(vargs)...);
}

template <class APP, class ... VARGS> inline Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::StartApp(System::App::Configuration & config, CString::View vendor, CString::View product, ArrayView <Pair <Key32, WString::View>> resource_paths, const char * entry, VARGS && ... vargs)
{
	return StartApp<APP>(config, {}, vendor, product, resource_paths, entry, std::forward<VARGS>(vargs)...);
}

template <class APP, class ... VARGS> inline Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::StartApp(System::App::Configuration & config, ArrayView <CString::View> cmdline, CString::View vendor, CString::View product, Key32 resources_subdomain, const char * entry, VARGS && ... vargs)
{
	return StartApp<APP>(config, cmdline, vendor, product, { { resources_subdomain, L"resources/" } }, entry, std::forward<VARGS>(vargs)...);
}

template <class APP, class ... VARGS> inline Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::StartApp(System::App::Configuration & config, ArrayView <CString::View> cmdline, CString::View vendor, CString::View product, ArrayView <Pair <Key32, WString::View>> resource_paths, const char * entry, VARGS && ... vargs)
{
	auto global = Global::Acquire(vendor, product, Detail::ExtractProjectDir(entry), resource_paths, cmdline);

	if constexpr (sizeof...(VARGS) == 0)
	{
		config.instance_ctr = [](Object & global, System::App & instance)
		{
			return Detail::Initialise(APP::Create());
		};
	}
	else if constexpr (sizeof...(VARGS) == 1)
	{
		config.instance_ctr = [args = MakeTuple(std::forward<VARGS>(vargs)...)](Object & global, System::App & instance)
		{
			return Detail::Initialise(APP::Create(args.a));
		};
	}
	else if constexpr (sizeof...(VARGS) == 2)
	{
		config.instance_ctr = [args = MakeTuple(std::forward<VARGS>(vargs)...)](Object & global, System::App & instance)
		{
			return Detail::Initialise(APP::Create(args.a, args.b));
		};
	}

	return global;
}

template <class APP, class VIEW> inline void Reflex::Bootstrap::PublishAppView(System::App::Configuration & config)
{
	Detail::PublishAppView(config, [](Object & instance) -> Unretained <GLX::Object>
	{
		return New<VIEW>(Cast<APP>(instance));
	});
}
