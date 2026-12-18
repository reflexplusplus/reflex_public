#include "instance.h"
#include "view.h"




//
//entrypoint

Reflex::Array <Reflex::Bootstrap::AudioPlugin::Class> PlateResonator::Instance::MakeClasses()
{
	constexpr CString::View kProductIdentifier = REFLEX_STRINGIFY(PRODUCT_PACKAGE_IDENTIFIER);
	constexpr CString::View kProductVersion = REFLEX_STRINGIFY(PRODUCT_VERSION);

	const UInt kNumClass = 1;
	const auto kPluginType = Class::kTypeAudioGenerator;

	//AudioUnit can not be published programatically, instead IDs are written into the plist
	//the standard AudioPlugin project writes the plist ids from the AU_COMPONENTS string
	constexpr CString::View kAudioUnitComponents = REFLEX_STRINGIFY(AU_COMPONENTS);
	constexpr CString::View kAudioUnitVendor4CC = REFLEX_STRINGIFY(AU_VENDOR_4CC);
	auto au_classes = Split(kAudioUnitComponents, ',');
	REFLEX_ASSERT(au_classes.GetSize() == kNumClass);

	Array <Class> classes(kNumClass);

	Class & cls = classes.GetFirst();

	cls.vendor = Bootstrap::global->vendor;
	cls.product = Bootstrap::global->product;
	cls.version = kProductVersion ? kProductVersion : ToView("1.0.0");

	cls.type = kPluginType;
	cls.category = Class::kUncategorised;


	//CLAP uid (required by Bootstrap::AudioPlugin)

	cls.clap.uid = kProductIdentifier;


	//VST3 uid

	auto sha = Data::SHA1(Data::Pack(kProductIdentifier));

	MemCopy(sha.GetData(), &cls.vst3.uid, 16);


	//AU uid & type

	if (kAudioUnitComponents)
	{
		auto parts = Split(au_classes.GetFirst(), ':');	//uid_4cc:type_4cc[:name]

		REFLEX_ASSERT(parts.GetSize() == 2 || parts.GetSize() == 3);

		if (parts.GetSize() > 2) cls.product = parts[2];

		auto write_4cc = [](CString::View uid)
		{
			REFLEX_ASSERT(uid.size == 4);
			UInt32 _4cc;
			auto dst = Reinterpret<UInt8>(&_4cc);
			dst[0] = uid[3];
			dst[1] = uid[2];
			dst[2] = uid[1];
			dst[3] = uid[0];
			return _4cc;
		};

		cls.audiounit.company_4cc = write_4cc(kAudioUnitVendor4CC);
		cls.audiounit.uid_4cc = write_4cc(parts[0]);

		auto idx = Search(Class::AudioUnit::kTypes, write_4cc(parts[1]));
		REFLEX_ASSERT_EX(idx, "unsupported AU component type");
		if (idx) cls.type = Class::Type(idx.value);
	}


	//parameters

	cls.num_params = kParameterCount;


	//io

	cls.channels_io = { 0, 2 };
	cls.midi_io = { false, false };

	return classes;
}

Reflex::Unretained <Reflex::Object> Reflex::System::AudioPlugin::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
#if REFLEX_DEBUG
	constexpr auto get_agent_args = [](ArrayView <CString::View> cmdline)
	{
		auto request_path = Join(Bootstrap::Detail::ExtractProjectDir(__FILE__), L"reflex_cmdline.json");

		if (auto request = File::Open(request_path))
		{
			File::Delete(request_path);

			return Data::DecodePropertySet(Data::kJsonFormat, request);
		}

		return Bootstrap::ParseCmdlineArgs(cmdline, true);
	};

	auto args = get_agent_args(cmdline);

	if (Data::GetBool(args, "terminate-on-assert"))
	{
		System::Detail::DebugBreak = [](const char * msg)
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
		};
	}
#endif

	Bootstrap::PublishAppView< ::PlateResonator::Instance, ::PlateResonator::View >(config);

	auto global = Bootstrap::StartAudioPlugin< ::PlateResonator::Instance >
	(
		config,
		"Reflex++",
		"Plate Resonator",
		{
			{ K32("PlateResonator"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);

#if REFLEX_DEBUG
	if (auto delay = Data::GetFloat32(args, "auto-quit", ToFloat32(Data::GetInt32(args, "auto-quit"))))
	{
		SetAbstractProperty(global, "auto-quit", Async::CreatePeriodicClock(delay, []()
		{
			System::App::Quit();
		}));
	}
#endif

	return global;
}
