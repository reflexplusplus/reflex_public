#include "../../../../include/reflex_ext/bootstrap/common/global.h"
#include "reflex_ext/bootstrap/common/functions.h"

#ifndef REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP
#include "reflex_ext/async/periodic_clock.h"
#include "../../../../include/reflex_ext/ide.h"
#endif

#if REFLEX_DEBUG && !defined(REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP)
#define BOOTSTRAP_DEBUGGING 1
#else
#define BOOTSTRAP_DEBUGGING 0
#endif




//
//

REFLEX_BEGIN_INTERNAL(Reflex::Bootstrap)

#if REFLEX_DEBUG
void TerminateWithStackTrace(const char * msg)
{
	auto file = Output::GetLogFile();

	file->Flush(true);

	File::WriteLine(file, "*** REFLEX_ASSERT ***");
	File::WriteLine(file, msg);

	System::Detail::EnumerateStackTrace(file.Adr(), [](void * pfile, UInt frame, const void * address, const char * symbol)
	{
		auto file = Cast<System::FileHandle>(pfile);

		char scratch[256];

		auto buffer = Reflex::Detail::FormatDebugOutput(scratch, " ", frame, address, symbol);

		File::WriteLine(*file, buffer);
	});

	file->Flush(true);

	System::Detail::Terminate(1);
}
#endif

#ifdef REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP

struct GlobalImpl : public Global
{
	GlobalImpl(CString::View vendor, CString::View product, WString::View project_dir, ArrayView <Pair <Key32, WString::View>> resource_paths = {}, WillRetain <Data::PropertySet> args = New<Data::PropertySet>())
		: Global(vendor, product, project_dir, resource_paths)
	{
		Data::SetPropertySet(*this, "cmdline", args);

		module.Init();
	}

	~GlobalImpl();

	Unretained <Object> CreateDeepLinkListener(const Function<void(CString::View)> &) override { return {}; }

	AlreadyRetained <Object> EnableIde(bool) override { return {}; }

	bool IdeEnabled() const override { return false; }

	void CommitPreferences() override;
};

#else

constexpr UInt32 kIDE = MakeKey32("bootstrap.ide");

struct GlobalImpl : public Global
{
	GlobalImpl(CString::View vendor, CString::View product, WString::View project_dir, ArrayView <Pair <Key32, WString::View>> resource_paths, WillRetain <Data::PropertySet> args);

	~GlobalImpl();

	Unretained <Object> CreateDeepLinkListener(const Function<void(CString::View)> & callback) override;

	AlreadyRetained <Object> EnableIde(bool enable) override;

	bool IdeEnabled() const override;

	void CommitPreferences() override;

	void OnSetProperty(Address address, Object & object) override;


	UInt8 m_ide_enabled;

	UInt8 m_flushcycle;

	State::Monitor m_prefs_monitor;

	Reference <Object> m_ide;

	Reference <Object> m_autoflushclock;

	SignalComponent <CString::View> m_deeplink_signal;
};

GlobalImpl::GlobalImpl(CString::View vendor, CString::View product, WString::View project_dir, ArrayView <Pair <Key32, WString::View>> resource_paths, WillRetain <Data::PropertySet> args)
	: Global(vendor, product, project_dir, resource_paths)
	, m_ide_enabled(kMaxUInt8)
	, m_flushcycle(0)
	, m_prefs_monitor(prefs)
	, m_autoflushclock(Async::CreateClock(this, [](GlobalImpl & self)
	{
		if (!(++self.m_flushcycle & 15))	//~4 x per sec
		{
			File::ResourcePool::Lock lock(self.resourcepool);

			if (GLX::module.IsInitialised())
			{
				GLX::Core::Context ctx;

				lock.PurgeIncremental();
			}
			else
			{
				lock.PurgeIncremental();
			}

			#if REFLEX_DEBUG || defined(REFLEX_ARCH_WEBASM)
			if (self.m_prefs_monitor.Poll())
			{
				self.CommitPreferences();
			}
			#endif
		}
	}))
{
	m_prefs_monitor.Poll();	//only save subsequent changes

	Data::SetPropertySet(*this, "cmdline", args);

#if REFLEX_DEBUG
	if (!prefs->QueryProperty<Data::BoolProperty>(kIDE)) Data::SetBool(prefs, kIDE, true);

	auto auto_quit = Data::GetFloat32(args, "auto-quit", ToFloat32(Data::GetInt32(args, "auto-quit")));

	if (auto_quit > 0.0f)
	{
		SetAbstractProperty(*this, "auto-quit", Async::CreatePeriodicClock(auto_quit, []()
		{
			System::App::Quit();
		}));
	}
#endif

	EnableIde(Data::GetBool(prefs, kIDE));

	module.Init();				//initialise dependent modules
}

AlreadyRetained <Object> GlobalImpl::EnableIde(bool enable)
{
	if (SetFiltered(m_ide_enabled, UInt8(enable)))
	{
		if (enable)
		{
			#if !REFLEX_DEBUG
			if (Data::GetBool(prefs, K32("bootstrap.log_file")))
			{
				auto logfile = Detail::MakeProductPath(System::kPathDesktop, vendor, product);
				File::MakePath(logfile);
				logfile.Append(ToWString(System::GetTime()));
				logfile.Push(File::kDot);
				logfile.Append(IDE::kTXT);

				Output::Enable(true, New<System::FileHandle>(logfile, System::FileHandle::kModeOverwrite));
			}
			else
			{
				Output::Enable(true, {});
			}
			#endif

			m_ide = IDE::Start(resourcepool, prefs);
		}
		else
		{
			m_ide.Clear();

			#if !REFLEX_DEBUG
			Output::Enable(false, {});
			#endif
		}

		Data::SetBool(prefs, kIDE, enable);

		GLX::Restart();
	}

	return m_ide;
}

bool GlobalImpl::IdeEnabled() const
{
	return True(m_ide);
}

void GlobalImpl::OnSetProperty(Address address, Object & object)
{
	if (address == MakeAddress<Data::CStringProperty>("DeepLinkUrl"))
	{
		m_deeplink_signal.Notify(Cast<Data::CStringProperty>(object)->value);

		AutoRelease(object);
	}
	else
	{
		PropertySet::OnSetProperty(address, object);
	}
}

Unretained <Object> GlobalImpl::CreateDeepLinkListener(const Function<void(CString::View)> & callback)
{
	return m_deeplink_signal.CreateListener(callback);
}

#endif

GlobalImpl::~GlobalImpl()
{
	module.Deinit();			//deinitialise dependent modules

	Data::PropertySet::Clear();	//destroy singletons and products before libs and freestyle global deestroyed

	CommitPreferences();

	Release(prefs);

	Release(resourcepool);
}

void GlobalImpl::CommitPreferences()
{
	prefs->Save(Detail::MakeProductPath(System::kPathUserData, vendor, product, Detail::kPrefsFilename));

#if !defined(REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP) && (REFLEX_DEBUG || defined(REFLEX_ARCH_WEBASM))
	m_prefs_monitor.Poll();	//consume changes made by store listeners
#endif
}

typedef Reflex::The <GlobalImpl> TheGlobal;

REFLEX_END_INTERNAL

Reflex::Detail::Module Reflex::Bootstrap::module("Reflex::Bootstrap");

Reflex::WString Reflex::Bootstrap::Detail::MakeProductPath(System::Path system_path, const CString::View & vendor, const CString::View & name, const WString::View & filename)
{
	return Join(System::GetPath(system_path), ToWString(vendor), File::kStroke, ToWString(name), File::kStroke, filename);
}

Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::Global::Acquire(CString::View vendor, CString::View product, WString::View project_dir, Key32 resources_subdomain)
{
#if !REFLEX_DEBUG && defined(REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP)
	// Existing console tools manage their own Release output.
	REFLEX_ASSERT_MAINTHREAD("Bootstrap::Global::Acquire");

	return TheGlobal::Acquire(vendor, product, project_dir);
#else
	return Acquire(vendor, product, project_dir, { { resources_subdomain, L"resources/" } });
#endif
}

Reflex::Unretained <Reflex::Bootstrap::Global> Reflex::Bootstrap::Global::Acquire(CString::View vendor, CString::View product, WString::View project_dir, ArrayView <Pair <Key32, WString::View>> resource_paths, ArrayView <CString::View> cmdline)
{
	REFLEX_ASSERT_MAINTHREAD("Bootstrap::Global::Acquire");

	if (TheGlobal::IsAwake()) return TheGlobal::Get();

#if REFLEX_DEBUG
	Output::Enable(true, New<System::FileHandle>(Join(project_dir, L"reflex_log.txt"), System::FileHandle::kModeOverwrite));
	Reflex::g_default_allocator->SetLeakLogPath(Join(project_dir, L"reflex_leaks.txt"));
#elif defined(REFLEX_BOOTSTRAP_TYPE_CONSOLE_APP)
	Output::Enable(false, {});
#endif

	auto args = Make<Data::PropertySet>([&]()
	{
#if BOOTSTRAP_DEBUGGING
		auto path = Join(project_dir, L"reflex_cmdline.json");

		if (System::Exists(path))
		{
			auto request = File::Open(path);

			File::Delete(path);

			return Data::DecodePropertySet(Data::kJsonFormat, request);
		}
#endif
		return ParseCmdlineArgs(cmdline, true);
	}());

#if REFLEX_DEBUG
	if (Data::GetBool(args, "terminate-on-assert")) System::Detail::DebugBreak = &TerminateWithStackTrace;
#endif

	return TheGlobal::Acquire(vendor, product, project_dir, resource_paths, args);
}

Reflex::Bootstrap::Global::Global(CString::View vendor, CString::View product, WString::View project_dir, ArrayView <Pair <Key32, WString::View>> resource_paths)
	: filesystem(NoRetain(File::VirtualFileSystem::Create(File::kdisk))),
	resourcepool(NoRetain(File::ResourcePool::Create(filesystem))),
	prefs(NoRetain(New<File::PersistentPropertySet>(Data::kPropertySetFormat))),
	vendor(vendor),
	product(product)
{
	Retain(resourcepool);

	Retain(prefs);

	REFLEX_ASSERT(vendor && product);

	{
		File::VirtualFileSystem::Lock lock(filesystem);

		lock.Attach(New<File::EnumerableEmbeddedResource::Locator>());

		lock.Attach(New<File::FileLocator>());

#if BOOTSTRAP_DEBUGGING
		if (project_dir)
		{
			for (auto & [subdomain, folder] : resource_paths)
			{
				lock.Attach(New<IDE::ProxyPath>(K32("res"), subdomain, File::ResolveRelativePath(Join(project_dir, folder))));
			}
		}
#endif
	}

	auto path = Detail::MakeProductPath(System::kPathUserData, vendor, product, Detail::kPrefsFilename);

	File::MakePath(File::SplitFilename(path).a);

	prefs->Open(path);
}

const Reflex::AlreadyRetained <Reflex::Bootstrap::Global> Reflex::Bootstrap::global = Reflex::Bootstrap::TheGlobal::Get<true>();

#undef BOOTSTRAP_DEBUGGING
