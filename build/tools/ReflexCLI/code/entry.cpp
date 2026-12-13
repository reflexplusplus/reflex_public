#include "project_gen.h"
#include "reflex_ext/bootstrap/console_app.h"




REFLEX_BEGIN_INTERNAL(ReflexCLI)

namespace CLI = Bootstrap::CLI;

constexpr WString::View kTemplatesFolder = L"templates/";
constexpr Key32 kTasks = "tasks";

struct ArgDef
{
	Key32 id;
	bool required;
};

constexpr ArgDef Arg(Key32 id)
{
	return { id, false };
}

constexpr ArgDef RequiredArg(Key32 id)
{
	return { id, true };
}

CString GetArgDescription(const Data::PropertySet & args, Key32 id)
{
	if (id.value == kFirstPositionalArg) return "positional argument 1";

	if (auto name = Data::GetKey(Data::GetKeyMap(args), id)) return Join("--", name);

	if (id.value >= kFirstPositionalArg)
	{
		return Join("positional argument ", ToCString(id.value - kFirstPositionalArg + 1));
	}

	return "argument";
}

void ValidateArgs(const Data::PropertySet & args, ArrayView<ArgDef> whitelist = {})
{
	for (auto & [address, value] : args.Iterate())
	{
		if (address.type_id == GetTypeID<Data::KeyMap>()) continue;

		switch (address.id.value)
		{
		case K32("command"):
		case K32("verbose"):
		case K32("args"): 
		case K32("terminate-on-assert"):
		case K32("auto-quit"):
			continue;
		default:
			Require(SearchValue<FieldCompare<&ArgDef::id>>(whitelist, address.id), "unexpected", GetArgDescription(args, address.id));
			break;
		}
	}

	for (auto & arg : whitelist)
	{
		if (arg.required && !args.QueryProperty<Data::CStringProperty>(arg.id))
		{
			CLI::ThrowError("missing required argument");
		}
	}
}

Array <WString> GetTemplateLibraryPaths()
{
	Array <WString> paths = { GetReflexPath() };

	for (auto & i : Data::GetWStringArray(Bootstrap::global->prefs, kTemplateLibraries))
	{
		paths.Push(i);
	}

	return paths;
}

void RegisterTemplateLibraryPath(const Data::PropertySet & args, bool add)
{
	auto path = CLI::GetFolder(args, "value", add);
	path = ResolveAbsolutePathCase(path);
	auto libraries = GetTemplateLibraryPaths();
	auto idx = Search<CaseInsensitive>(libraries, path);
	if (add)
	{
		if (!idx && File::IsDirectory(Join(path, kTemplatesFolder))) libraries.Push(path);
	}
	else if (idx)
	{
		libraries.Remove(idx.value);
	}
	Remove<CaseInsensitive>(libraries, GetReflexPath());
	Data::SetWStringArray(Bootstrap::global->prefs, kTemplateLibraries, libraries);
}

CString GetTemplateID(const TemplateDefinition & tmpl)
{
	return ToCString(File::SplitFilename(File::RemoveTrailingStroke(tmpl.folder)).b);
}

WString PromptValue(System::FileHandle & std_in, System::FileHandle & std_out, WString::View default_value = {}, WString::View default_label = {})
{
	CString prompt;
	
	if (default_value) prompt = Join(kColourDim, "[", ToCString(default_label ? default_label : default_value), "]: ", kColourDefault);

	std_out.Write(prompt.GetData(), prompt.GetSize());
	std_out.Flush(true);

	char buffer[1024];

	auto n = std_in.Read(buffer, GetArraySize(buffer));

	const char * pbuffer = buffer;

	CString::View cbuffer = { pbuffer, n };

	cbuffer = Data::Detail::ReadLine(cbuffer);
	cbuffer = Trim(cbuffer);

	WString trimmed = ToWString(cbuffer);

	return trimmed ? trimmed : Join(default_value);
}

bool PromptBool(System::FileHandle & std_in, System::FileHandle & std_out, CString::View title, bool default_value)
{
	File::WriteLine(std_out, Join(kColourDefault, title, kColourDim, '?', kColourDefault));

	WString::View choices[] = { L"n", L"y" };
	WString prompt = L"n/y";
	prompt[default_value ? 2 : 0] = Uppercase(prompt[default_value ? 2 : 0]);

	auto value = PromptValue(std_in, std_out, choices[default_value], prompt);
	
	return CaseInsensitive::eq(value, choices[true]);
}

Array <CString::View> FindTargets(const CString::View & arg)
{
	Array <CString::View> targets;

	for (auto & raw : Split(arg, ','))
	{
		auto value = Trim(raw);

		if (auto ptarget = SearchValue<NormalizedStringCompare>(ToView(kBuildPlatforms), value))
		{
			if (!Search(targets, *ptarget)) targets.Push(*ptarget);
		}
		else if (auto system = SearchValue<NormalizedStringCompare>(ToView(kMetaSystems), value))
		{
			if (!Search(targets, *system)) targets.Push(*system);
		}
		else
		{
			CLI::ThrowError("invalid --target value");
		}
	}

	return targets;
}

Array<CString::View> GetHostDefaultGenerationPlatforms()
{
	switch (System::kPlatform)
	{
	case System::kPlatformWindows: return { "windows", "android", "web" };
	case System::kPlatformMacOS: return { "macos", "ios", "android", "web" };
	case System::kPlatformLinux: return { "linux", "android", "web" };
	default: return {};
	}
}

const TemplateDefinition * SearchTemplate(const ArrayView <TemplateDefinition> & templates, const CString::View & value)
{
	for (auto & tmpl : templates)
	{
		if (NormalizedStringCompare::eq(GetTemplateID(tmpl), value)) return &tmpl;
	}

	return nullptr;
}

Array <TemplateDefinition> GetTemplates()
{
	Array <TemplateDefinition> templates;

	for (auto & i : GetTemplateLibraryPaths())
	{
		auto root = Join(i, kTemplatesFolder);
		auto [folders, files] = File::List(root, true);
		for (auto & folder : folders)
		{
			auto tmpl = DecodeTemplate(OpenTemplateCfg(Join(root, folder.key)));
			if (tmpl.name)
			{
				Require(!SearchTemplate(templates, GetTemplateID(tmpl)), "template", Join("duplicate template id ", GetTemplateID(tmpl)));
				templates.Push(std::move(tmpl));
			}
		}
	}

	return templates;
}

void Create(const Data::PropertySet & args, System::FileHandle & std_out)
{
	GlobalVariables variables(args);
	auto std_in = Make<System::FileHandle>(System::FileHandle::kStandardStreamIn);

	const auto prompt_required = [&std_out, std_in](CString::View title, WString::View default_value = {}) -> WString
	{
		File::WriteLine(std_out, Join(title, ':'));

		while (true)
		{
			if (auto value = PromptValue(*std_in, std_out, default_value))
			{
				return value;
			}
		}
	};

	auto prefs = Data::AcquirePropertySet(Bootstrap::global->prefs, K32("create"));

	Array <Variable> prompted_inputs;
	Array <Pair<CString>> string_inputs;

	auto select = [&args, &std_out, std_in, prefs](CString::View id, bool multi, ArrayView <CString> valid, bool allow_all = false) -> CString
	{
		Array <CString> rtn;

		if (auto property = Data::GetCString(args, id))
		{
			if (allow_all && CaseInsensitive::eq(Trim(property), "all")) return Merge(valid, ',');

			auto parts = Split(property, ',');

			for (auto & i : parts)
			{
				rtn.Push(Lowercase(i));
			}
		}
		else
		{
			File::WriteLine(std_out, Join(id, ':'));

			REFLEX_LOOP(idx, valid.size)
			{
				CLI::Print(std_out, Join(kColourDim, ToCString(idx + 1), ": ", valid[idx], kColourDefault));
			}

			auto default_value = Data::GetWString(prefs, id);
			if (allow_all && default_value.Empty()) default_value = L"all";

			auto prompt = PromptValue(std_in, std_out, default_value);

			if (allow_all && CaseInsensitive::eq(prompt, L"all")) return Merge(valid, ',');

			auto parts = Split(prompt, ',');

			for (auto & i : parts)
			{
				i = Trim(i);

				if (i)
				{
					if (Data::Detail::CharToType(char(i.GetFirst())) == Data::Detail::kCharTypeNumber)
					{
						auto idx = ToUInt32(i);

						if (idx > 0 && idx <= valid.size)
						{
							rtn.Push(valid[idx - 1]);
						}
					}
					else
					{
						rtn.Push(ToCString(i));
					}
				}
			}
		}

		if (rtn.Empty()) goto Fail;

		if (!multi && rtn.GetSize() != 1) goto Fail;

		for (auto & i : rtn)
		{
			if (!Search(valid, i)) goto Fail;
		}

		return Merge(rtn, ',');

		Fail:
		CLI::ThrowError(Join("invalid --", id));
		return {};
	};

	auto templates = GetTemplates();

	Array <ArgDef> allowed_args = { Arg("template"), Arg("output"), Arg("generate"), Arg("overwrite"), Arg("variables") };

	for (auto & tmpl : templates)
	{
		for (auto & token : tmpl.strings) allowed_args.Push(Arg(token.id));
		for (auto & token : tmpl.paths) allowed_args.Push(Arg(token.id));
	}

	ValidateArgs(args, allowed_args);

	Array <CString> template_ids = MakeArray(templates, [](const TemplateDefinition & tmpl)
	{
		return GetTemplateID(tmpl);
	});

	auto template_from_args = True(Data::GetCString(args, "template"));

	CString template_arg = select("template", false, template_ids);

	if (!template_from_args) prompted_inputs.Push({ "template", ToWString(template_arg) });

	auto ptmpl = SearchTemplate(templates, template_arg);

	Tuple <bool, const Array <TokenDefinition> &, Array <Variable>> groups[] =
	{
		{ false, ptmpl->strings },
		{ true, ptmpl->paths }
	};

	for (auto & group : groups)
	{
		for (auto & token : group.b)
		{
			WString value;

			if (group.a)
			{
				if (auto arg = CLI::GetFolder(args, token.id, false))
				{
					value = arg;
				}
				else
				{
					value = prompt_required(token.id, Data::GetWString(prefs, token.id));

					value = CLI::Detail::ExpandPath(token.id, value, true, false);

					prompted_inputs.Push({ Join(token.id), value });
				}
			}
			else
			{
				if (auto arg = Data::GetCString(args, token.id))
				{
					value = ToWString(arg);
				}
				else
				{
					value = prompt_required(token.id, Data::GetWString(prefs, token.id));

					prompted_inputs.Push({ Join(token.id), value });
				}
			}

			if (!group.a) string_inputs.Push({ token.id, ToCString(value) });

			group.c.Push({ token.token, value });
		}
	}

	auto output = CLI::GetFolder(args, "output", false);

	if (output.Empty())
	{
		auto current_dir = System::GetCurrentDirectory();

		output = prompt_required("output", current_dir);

		output = File::CorrectStrokes(output);

		if (output.GetFirst() != L'~' && !System::IsAbsolutePath(output))
		{
			output = Join(current_dir, output);
		}

		output = CLI::Detail::ExpandPath("output", output, true, false);
	}

	output = File::CorrectTrailingStroke(output);

	//check not in REFLEX_PATH path, except REFLEX_PATH/temp/...

	if (auto reflex_path = GetReflexPath())
	{
		if (CaseInsensitive::eq(Left<true>(output, reflex_path.GetSize()), reflex_path))
		{
			if (!CaseInsensitive::eq(Mid<true>(output, reflex_path.GetSize(), 4), ToView(L"tmp/")))
			{
				CLI::ThrowError("invalid output path, pass --output <folder> to a location outside the reflex repository");
			}
		}
	}

	Require(True(ptmpl->platforms), "template platforms", "undefined");

	Array <CString::View> targets;
	if (Data::GetCString(args, "generate"))
	{
		Array<CString> generators = ptmpl->platforms;
		for (auto system : kMetaSystems) if (!Search(generators, system)) generators.Push(system);
		targets = FindTargets(select("generate", true, generators, true));
	}
	else
	{
		targets = GetHostDefaultGenerationPlatforms();
	}

	Optional <bool> overwrite(CLI::GetBool(args, "overwrite"), prompted_inputs.Empty());

	CreateProject(*ptmpl, groups[0].c, groups[1].c, targets, output, std_in, std_out, [&std_in, &std_out, &overwrite](const WString & path)
	{
		if (!overwrite.set)
		{
			overwrite = PromptBool(std_in, std_out, "Overwrite files (cfg,h,cpp,c,glx)", false);
		}
		return overwrite.value;
	});

	for (auto & input : prompted_inputs) Data::SetWString(prefs, input.name, input.value);
}

WString GetProjectFolder(const Data::PropertySet & args)
{
	if (Data::GetCString(args, "path")) return CLI::GetFolder(args, "path", true);

	return System::GetCurrentDirectory();
}

Reference <ProjectGen::Project> GetProject(const Data::PropertySet & args)
{
	Array<Reference<ProjectGen::Project>> projects;
	return ProjectGen::Project::Acquire(projects, CLI::GetFilename(args, "path", true, "project.cfg"));
}

WString GetGeneratedPlatformFolder(const ProjectGen::Project & project, CString::View platform)
{
	return Join(project.GetRoot(), project.GetGeneratedDirectory(), ToWString(platform), File::kStroke);
}

void Build(const Data::PropertySet & args, System::FileHandle & std_out)
{
	GlobalVariables variables(args);
	auto first = Data::GetCString(args, kFirstPositionalArg);
	auto all = first == "all";
	auto configuration = first;
	Array<CString::View> platforms;
	auto destination = CLI::GetString(args, "destination");
	auto target = CLI::GetString(args, "target");
	if (Search(kBuildPlatforms, first))
	{
		platforms.Push(first);
		configuration = Data::GetCString(args, kFirstPositionalArg + 1);
	}
	else
	{
		Require(all || !Data::GetCString(args, kFirstPositionalArg + 1), "expected build arguments", "[platform|all] [configuration]");
		if (all) configuration = Data::GetCString(args, kFirstPositionalArg + 1);
		Require(!destination, "unexpected --destination", "specify ios explicitly to select an iOS destination");
		auto project = GetProject(args);
		for (auto platform : GetHostDefaultGenerationPlatforms())
		{
			auto index = Search(kBuildPlatforms, platform);
			REFLEX_ASSERT(index);
			for (auto & target : project->GetTargets())
			{
				if (!target->IsLibrary() && target->FindPlatform(BuildPlatform(index.value)))
				{
					platforms.Push(platform);
					break;
				}
			}
			// The first host default is its native platform; only 'all' selects the rest.
			if (!all) break;
		}
	}

	Require(!platforms.Empty(), "build failed", all ? "no project platforms supported by the current host" : "project does not support the host's native platform; specify a platform explicitly");
	auto path = CLI::GetFilename(args, "path", true, "project.cfg");
	bool failed = false;
	for (auto platform : platforms)
	{
		File::WriteLine(std_out, Join("* building ", platform, configuration ? Join(" ", configuration) : CString {}, " *"));
		try
		{
			ProjectGen::Build(path, platform, configuration, destination, target, std_out);
		}
		catch (const CString & error)
		{
			failed = true;
			Bootstrap::CLI::Print(std_out, Bootstrap::CLI::kColourBrightRed, Join(platform, ": ", error));
		}
		File::WriteLine(std_out);
	}
	Require(!failed, "build failed", "one or more platform builds failed; all selected platforms were attempted");
}

void Generate(const Data::PropertySet & args, bool fresh, System::FileHandle & std_out)
{
	GlobalVariables variables(args);
	Array <CString::View> platforms;
	auto key = kFirstPositionalArg;
	while (auto platform = Data::GetCString(args, key++))
	{
		Require(True(Search(kBuildPlatforms, platform)) || platform == kMetaSystems[kMetaSystemCMake], "expected generation output", "<windows|macos|ios|android|linux|web|cmake>...");
		platforms.Push(platform);
	}
	if (platforms.Empty()) platforms = GetHostDefaultGenerationPlatforms();

	ProjectGen::Generate(CLI::GetFilename(args, "path", true, "project.cfg"), platforms, fresh, std_out);
}

void Run(const Data::PropertySet & args, System::FileHandle & std_out)
{
	auto command = Data::GetCString(args, kFirstPositionalArg);
	Require(True(command), "expected command", "<command> [args...]");

	Array<WString> command_args;
	for (UInt index = 1; auto arg = Data::GetCString(args, kFirstPositionalArg + index); ++index) command_args.Push(ToWString(arg));
	auto exit_code = RunCommandEx(ToWString(command), command_args, &std_out);
	if (!exit_code) ThrowError("run failed", Join(command, " did not return an exit code"));
	if (exit_code.value != 0) ThrowError("run failed", Join(command, " exited with code ", ToCString(exit_code.value)));
}

void Edit(const Data::PropertySet & args)
{
	GlobalVariables variables(args);
	auto platform = Data::GetCString(args, kFirstPositionalArg, kBuildPlatforms[System::kPlatform]);
	auto project = GetProject(args);
	auto directory = GetGeneratedPlatformFolder(project, platform);

	auto get_ide_project = [&project, &directory](WString::View extension)
	{
		return Join(directory, ToWString(project->GetName()), File::kDot, extension);
	};

	auto open_vscode = [&project]()
	{
#if defined(REFLEX_OS_WINDOWS)
		// The Windows PATH launcher is code.cmd; use PowerShell to resolve it and
		// pass the folder literally, including spaces and shell metacharacters.
		auto root = PlatformPath(project->GetRoot(), System::kPlatformWindows);
		auto command = Join(L"$ErrorActionPreference = 'Stop'; & code '", Replace(root, L"'", L"''"), L"'; exit $LASTEXITCODE");
		bool success = RunCommand(L"powershell.exe", { L"-NoProfile", L"-NonInteractive", L"-Command", command });
#else
		bool success = RunCommand(L"code", { project->GetRoot() });
#endif
		Require(success, "edit failed", "could not launch VS Code; install VS Code and make its code launcher available on PATH");
	};

	switch (MakeKey32(platform))
	{
	case K32("windows"):
		Require(System::Open(get_ide_project(L"sln")), "edit failed", "could not open Visual Studio");
		return;

	case K32("macos"):
	case K32("ios"):
		Require(System::Open(get_ide_project(L"xcworkspace")), "edit failed", "could not open Xcode");
		return;

	case K32("android"):
	{
#if defined(REFLEX_OS_WINDOWS)
		auto studio = WString(L"C:/Program Files/Android/Android Studio/bin/studio64.exe");
		Require(File::Exists(studio) && RunCommand(L"cmd.exe", { L"/d", L"/c", L"start", L"", studio, directory }), "edit failed", "could not open Android Studio");
#else
		Require(RunCommand(L"/usr/bin/open", { L"-a", L"Android Studio", directory }), "edit failed", "could not open Android Studio");
#endif
		return;
	}

	case K32("linux"):
	case K32("cmake"):
	case K32("web"):
		open_vscode();
		return;

	default:
		ThrowError("expected platform", "<windows|macos|ios|android|linux|web|cmake>");
		return;
	}
}

void UnsetPersistentVariable(Data::PropertySet & variables, Key32 id)
{
	Data::UnsetBool(variables, id);
	Data::UnsetKey32(variables, id);
	Data::UnsetCString(variables, id);
}

WString GetPathArgument(const Data::PropertySet & args, bool check_exists, CString::View default_filename)
{
	return CLI::GetFilename(args, "path", check_exists, Data::GetCString(args, kFirstPositionalArg, default_filename));
}

void ExportState(const Data::PropertySet & args, System::FileHandle & std_out)
{
	auto path = GetPathArgument(args, false, "tasks.cfg");
	if (File::Exists(path))
	{
		auto std_in = Make<System::FileHandle>(System::FileHandle::kStandardIn);
		if (!PromptBool(*std_in, std_out, Join("Replace existing file ", EncodeUTF8(path)), false)) return;
	}

	Data::PropertySet root;
	auto root_keymap = Data::AcquireKeyMap(root);
	Data::RegisterKey(root_keymap, "tasks");
	Data::RegisterKey(root_keymap, "variables");
	Data::RegisterKey(root_keymap, "id");
	Data::RegisterKey(root_keymap, "directory");
	Data::RegisterKey(root_keymap, "commands");
	Data::RegisterKey(root_keymap, "arguments");

	for (auto i : { kTasks, kPersistentVariables })
	{
		if (auto tasks = Data::GetPropertySet(Bootstrap::global->prefs, i))
		{
			Data::Assimilate(root_keymap, Data::GetKeyMap(tasks));
			auto copy = New<Data::PropertySet>(*tasks);
			Data::UnsetAll<Data::Key32Property>(copy);
			Data::SetPropertySet(root, i, copy);
		}
	}

	Require(File::Save(path, Data::EncodePropertySet(Data::kPropertySheetFormat, root)), "export failed", path);
}

void ImportState(const Data::PropertySet & args, System::FileHandle & std_out)
{
	auto path = GetPathArgument(args, true, "tasks.cfg");
	Data::PropertySet options;
	Data::SetBool(options, kBuildPlatforms[System::kPlatform], true);	// Build-platform entries follow System::Platform.
	auto imported = Data::DecodePropertySet(Data::kPropertySheetFormat, File::Open(path), options);
	if (auto error = Data::GetError(imported)) ThrowError(error.value.c, ToCString(error.value.a));
	auto keymap = Data::GetKeyMap(imported);
	if (auto error = Data::GetError(imported)) ThrowError(ToCString(error.value.a), error.value.c);
	auto task_file_directory = File::RemoveTrailingStroke(File::SplitFilename(path).a);

	if (auto variables = Data::GetPropertySet(imported, kPersistentVariables))
	{
		auto persistent = Data::AcquirePropertySet(Bootstrap::global->prefs, kPersistentVariables);
		Data::Assimilate(Data::AcquireKeyMap(persistent), keymap);
		for (auto & [address, value] : variables->Iterate())
		{
			if (address.type_id == GetTypeID<Data::KeyMap>()) continue;
			auto name = Data::GetKey(keymap, address.id);
			Require(IsVariableName(name), "invalid variable", name);
			UnsetPersistentVariable(persistent, name);
			auto is_string = address.type_id == GetTypeID<Data::CStringProperty>();
			if (is_string || address.type_id == GetTypeID<Data::BoolProperty>())
			{
				if (is_string) Data::SetKey32(persistent, name, Cast<Data::CStringProperty>(value)->value);

				persistent->SetProperty(address, value);
				File::WriteLine(std_out, Join("imported variable ", name));
			}
			else
			{
				ThrowError("invalid variable", name);
			}
		}
	}

	if (auto tasks = Data::GetPropertySet(imported, kTasks))
	{
		auto persistent = Data::AcquirePropertySet(Bootstrap::global->prefs, kTasks);
		Data::Assimilate(Data::AcquireKeyMap(persistent), keymap);
		for (auto & [address, task] : tasks->Iterate<Data::PropertySet>())
		{
			auto id = Data::GetKey(keymap, address.id);
			auto directory = Data::GetWString(task, "directory");
			auto commands = Data::GetCStringArray(task, "commands");
			Require(True(id) && directory && commands.size, "invalid task", "tasks require id, directory, and commands");
			Data::SetWString(task, "directory", Replace(directory, L"$(TASK_FILE_DIRECTORY)", task_file_directory));
			Data::SetCStringArray(task, "commands", MakeArray(commands, [replace = EncodeUTF8(task_file_directory)](CString::View i)
			{
				return Replace(i, "$(TASK_FILE_DIRECTORY)", replace);
			}));

			Array<CString> arguments;
			for (auto & argument : GetCStrings(task, "arguments"))
			{
				Require(IsVariableName(argument) && !Search(arguments, argument), "invalid task argument", argument);
				arguments.Push(argument);
			}
			File::WriteLine(std_out, Join("imported task ", Data::GetKey(keymap, address.id)));
		}
		Data::Assimilate(*persistent, tasks);
	}
}

const CLI::TaskDef kCommands[] =
{
	CLI::MakeTask("help", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		const auto print_arg = [&std_out](bool optional, CString::View name, CString::View description)
		{
			const auto kColourWhite = CLI::Detail::kColours[CLI::kColourWhite];
			const auto kColourName = optional ? kColourDim : kColourWhite;
			const auto kColourText = optional ? kColourDim : kColourDefault;

			File::WriteLine(std_out, Join(kColourName, name, ' ', kColourText, description, kColourDefault));
		};

		const auto show_overview = [&]()
		{
			PrintCommandWithDescription(std_out, "doc", "browse documentation");

			File::WriteLine(std_out);
			PrintCommandWithDescription(std_out, "create", "create a new project from a template");
			PrintCommandWithDescription(std_out, "templates", "list available project templates");
			//PrintCommandWithDescription(std_out, "template-libraries", "list registered template libraries");
			//PrintCommandWithDescription(std_out, "add-template-library", "register a library's project templates");
			//PrintCommandWithDescription(std_out, "remove-template-library", "unregister a library's project templates");

			File::WriteLine(std_out);
			PrintCommandWithDescription(std_out, "generate", "generate platform projects from project.cfg");
			PrintCommandWithDescription(std_out, "open", "open a project folder in the system file manager");
			PrintCommandWithDescription(std_out, "edit", "open a generated IDE project or the project folder in VS Code");
			PrintCommandWithDescription(std_out, "clean", "regenerate platform projects from scratch");
			PrintCommandWithDescription(std_out, "build", "build generated platform projects");
			PrintCommandWithDescription(std_out, "set", "set a build variable");
			PrintCommandWithDescription(std_out, "get", "view a build variable");
			PrintCommandWithDescription(std_out, "get-secret --key NAME", "write a stored secret to stdout");
			PrintCommandWithDescription(std_out, "set-secret --key NAME [--path FILE]", "store a secret from a file or stdin");
			PrintCommandWithDescription(std_out, "unset-secret --key NAME", "remove a stored secret");
			PrintCommandWithDescription(std_out, "unset", "remove a build variable");
			PrintCommandWithDescription(std_out, "variables", "list build variables");
			PrintCommandWithDescription(std_out, "export", "export variables");
			PrintCommandWithDescription(std_out, "import", "import variables");
			PrintCommandWithDescription(std_out, "build-resources", "build Reflex++ resource output for a source file");
			PrintCommandWithDescription(std_out, "build-plist", "generate an Info.plist file for a supported target");
			PrintCommandWithDescription(std_out, "touch <file>", "set a file's access and modification times to the current time");

			File::WriteLine(std_out);
			PrintCommandWithDescription(std_out, "install", "install or update the SDK");
			PrintCommandWithDescription(std_out, "version", "show the installed SDK or repository version");
			PrintCommandWithDescription(std_out, "versions", "list available SDK versions");
			PrintCommandWithDescription(std_out, "where", "show the install location");
			PrintCommandWithDescription(std_out, "set-path", "select the SDK installation used by new terminal sessions");

			//custom task api not documented
			//PrintCommandWithDescription(std_out, "run", "run a command with arguments");

			File::WriteLine(std_out);
			File::WriteLine(std_out, Join(kColourDim, "use ", kColourDefault, "reflex help [command]", kColourDim, " for more info", kColourDefault));
		};

		const auto show_command_help = [&](CString::View command)
		{
			switch (MakeKey32(command))
			{
			case K32("create"):
				print_arg(false, "--template <id>", "the template to create");
				print_arg(false, "--vendor <vendor>", "the vendor name for the new project");
				print_arg(false, "--product <product>", "the product name for the new project");
				print_arg(false, "--output <folder>", "the destination folder for the generated project");
				print_arg(true, "--generate <list>", "override the platform projects generated for the current host");
				print_arg(true, "--overwrite false", "allow overwriting source files");
				print_arg(true, "--variables <PropertySheet>", "command-only boolean/string overrides, taking precedence over persistent variables");
				return;

			case K32("generate"):
				print_arg(true, "--path <path>", "the project.cfg description to generate, defaults to ./project.cfg");
				print_arg(true, "[platform]...", "platforms to generate, defaults to platforms compatible with the current host");
				print_arg(true, "[cmake|vscode]", "optional meta systems; VS Code is generated by default");
				print_arg(true, "--vscode <bool>", "recreate disposable .vscode configuration, defaults to true");
				print_arg(true, "--fresh", "clear selected generated platform projects before regenerating");
				print_arg(true, "--variables <PropertySheet>", "command-only boolean/string overrides, taking precedence over persistent variables");
				return;

			case K32("build"):
				print_arg(true, "[platform|all]", "defaults to the host's native platform; all selects enabled project platforms compatible with the current host");
				print_arg(true, "[configuration]", "run only this configuration, for example debug; defaults to all configurations");
				print_arg(true, "--destination <device|simulator|all>", "select an iOS Xcode destination, defaults to all");
				print_arg(true, "--target <name>", "build one compiled cfg target and its dependencies");
				print_arg(true, "--path <project.cfg>", "the project description, defaults to ./project.cfg");
				print_arg(true, "--variables <PropertySheet>", "command-only boolean/string overrides, taking precedence over persistent variables");
				return;

			case K32("clean"):
				print_arg(true, "[platform]...", "platforms to regenerate from scratch, defaults to platforms compatible with the current host");
				print_arg(true, "--vscode <bool>", "recreate disposable .vscode configuration, defaults to true");
				print_arg(true, "--path <project.cfg>", "the project description, defaults to ./project.cfg");
				print_arg(true, "--variables <PropertySheet>", "command-only boolean/string overrides, taking precedence over persistent variables");
				return;

			case K32("run"):
				print_arg(false, "<command> [args...]", "run a command with arguments");
				return;

			case K32("install"):
				print_arg(false, "[version]", "the requested SDK version to install, leave unspecified for latest");
				print_arg(true, "--platforms <windows|macos|linux|android|ios|web[,..]>", "the platform packages to install");
				print_arg(true, "--path <folder>", "install the SDK to a specific location");
				print_arg(true, "--test true", "download and extract packages without moving files into place");
				return;

			case K32("doc"):
				DocHelp(std_out);
				return;

			case K32("build-resources"):
				print_arg(true, "<file> or --path <file>", "the resources.xml description to build, defaults to ./resources.xml");
				return;

			case K32("touch"):
				print_arg(false, "<file>", "the existing file whose access and modification times to update");
				return;

			case K32("build-plist"):
				print_arg(false, "--target <app|audioapp|ios_app|ios_audioapp|vst2|vst3|clap|au|auv3|aax>", "the plist target type to generate");
				print_arg(false, "--output <path>", "the output plist file path");
				print_arg(false, "--product <name>", "the product name to embed");
				print_arg(true, "--executable <name>", "the bundle executable name, defaults to the product name");
				print_arg(false, "--bundle_id <id>", "the bundle identifier");
				print_arg(false, "--version <x.y.z>", "the product version string");
				print_arg(true, "--app_store_category <id>", "the App Store category identifier");
				print_arg(true, "--vendor <name>", "the vendor name to embed");
				print_arg(true, "--au_components <id:type[:name],...>", "Audio Unit component records (4CC subtype and type)");
				print_arg(true, "--au_manufacturer <4cc>", "the Audio Unit manufacturer code");
				print_arg(true, "--min_macos <version>", "the minimum macOS version (LSMinimumSystemVersion)");
				print_arg(true, "--min_ios <version>", "the minimum iOS version (MinimumOSVersion)");
				return;

			case K32("version"):
			case K32("versions"):
			case K32("templates"):
			case K32("template-libraries"):
			case K32("where"):
				print_arg(true, "no arguments", "");
				return;

			case K32("open"):
				print_arg(true, "--path <folder>", "the project folder, defaults to the working folder");
				return;

			case K32("edit"):
				print_arg(true, "[platform]", "defaults to the host platform; uses VS Code where no dedicated IDE is supported");
				print_arg(true, "--path <project.cfg>", "the project description, defaults to ./project.cfg");
				return;

			case K32("set-path"):
				print_arg(false, "<folder>", "the Reflex++ repository to select");
				return;

			case K32("add-template-library"):
				print_arg(false, "<folder>", "the library root containing templates/library.cfg");
				return;

			case K32("remove-template-library"):
				print_arg(false, "<folder>", "the previously registered library root");
				return;

			case K32("set"):
				print_arg(false, "<name> [value]", "set a variable; omitted value defaults to true; true and false are stored as booleans");
				return;

			case K32("get"):
				print_arg(false, "<name>", "view a persistent project variable");
				return;

			case K32("unset"):
				print_arg(false, "<name>", "remove a persistent project variable");
				return;

			case K32("variables"):
				print_arg(true, "no arguments", "list persistent project variables");
				return;

			case K32("export"):
				print_arg(true, "<file> or --path <file>", "the export file path, defaults to ./tasks.cfg");
				return;

			case K32("import"):
				print_arg(true, "<file> or --path <file>", "the import file path, defaults to ./tasks.cfg");
				return;

			default:
				show_overview();
				return;
			}
		};

		if (auto command = Data::GetCString(args, kFirstPositionalArg))
		{
			show_command_help(command);
		}
		else
		{
			show_overview();
		}
	}),
	CLI::MakeTask("where", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		if (auto path = GetReflexPath())
		{
			File::WriteLine(std_out, path);
		}
		else
		{
			CLI::ThrowError("Reflex SDK not found: the CLI executable must be located inside a Reflex SDK installation");
		}
	}),
	CLI::MakeTask("open", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path") });
		Require(System::Open(GetProjectFolder(args)), "open failed", "could not open the project folder");
	}),
	CLI::MakeTask("edit", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path"), Arg(kFirstPositionalArg) });
		Edit(args);
	}),
	CLI::MakeTask("set-path", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		SetPath(ResolveAbsolutePathCase(CLI::GetFolder(args, "value", true)), std_out);
	}),
	CLI::MakeTask("template-libraries", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		for (auto & i : GetTemplateLibraryPaths()) File::WriteLine(std_out, i);
	}),
	CLI::MakeTask("add-template-library", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		RegisterTemplateLibraryPath(args, true);
	}),
	CLI::MakeTask("remove-template-library", [](const Data::PropertySet & args, System::FileHandle &)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		RegisterTemplateLibraryPath(args, false);
	}),
	CLI::MakeTask("templates", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("detail") });
		auto templates = GetTemplates();

		if (CLI::GetBool(args, "detail"))
		{
			Data::PropertySet root;

			auto keymap = Data::AcquireKeyMap(root);

			Data::RegisterKey(keymap, "folder");
			Data::RegisterKey(keymap, "name");
			Data::RegisterKey(keymap, "id");
			Data::RegisterKey(keymap, "token");
			Data::RegisterKey(keymap, "description");
			Data::RegisterKey(keymap, "platforms");
			Data::RegisterKey(keymap, "input");
			Data::RegisterKey(keymap, "paths");
			Data::RegisterKey(keymap, "strings");

			UInt idx = 0;

			for (auto & tmpl : templates)
			{
				EncodeTemplate(tmpl, Data::AcquirePropertySet(root, idx++));
			}

			File::WriteBytes(std_out, Data::EncodePropertySet(Data::kPropertySheetFormat, root));
		}
		else
		{
			for (auto & tmpl : templates) File::WriteLine(std_out, GetTemplateID(tmpl));
		}
	}),
	CLI::MakeTask("install", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg(kFirstPositionalArg), Arg("platforms"), Arg("path"), Arg("test") });
		Install(Data::GetCString(args, kFirstPositionalArg), CLI::GetStringArray(args, "platforms"), CLI::GetFolder(args, "path", false), CLI::GetBool(args, "test"), std_out);
	}),
	CLI::MakeTask("version", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		GetVersion(std_out);
	}),
	CLI::MakeTask("versions", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		ListVersions(std_out);
	}),
	CLI::MakeTask("doc", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("root"), Arg("parent"), Arg(kFirstPositionalArg), Arg(kFirstPositionalArg + 1) });
		Doc(args, std_out);
	}),
#if REFLEX_DEBUG
	CLI::MakeTask("export-generate-doc", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, {});
		std_out.Flush(true);
		ProjectGen::ExportDocumentationSymbols();
	}),
#endif
	CLI::MakeTask("create", &Create),
	CLI::MakeTask("generate", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, 
		{
			Arg("path"),
			Arg("fresh"),
			Arg("variables"),
			Arg("vscode"),
			Arg(kFirstPositionalArg),
			Arg(kFirstPositionalArg + 1),
			Arg(kFirstPositionalArg + 2),
			Arg(kFirstPositionalArg + 3),
			Arg(kFirstPositionalArg + 4),
			Arg(kFirstPositionalArg + 5),
			Arg(kFirstPositionalArg + 6),
			Arg(kFirstPositionalArg + 7)
		});

		Generate(args, CLI::GetBool(args, "fresh"), std_out);
	}),
	CLI::MakeTask("build", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path"), Arg("destination"), Arg("target"), Arg("variables"), Arg(kFirstPositionalArg), Arg(kFirstPositionalArg + 1) });
		Build(args, std_out);
	}),
	CLI::MakeTask("clean", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, 
		{
			Arg("path"),
			Arg("variables"),
			Arg("vscode"),
			Arg(kFirstPositionalArg),
			Arg(kFirstPositionalArg + 1),
			Arg(kFirstPositionalArg + 2),
			Arg(kFirstPositionalArg + 3),
			Arg(kFirstPositionalArg + 4),
			Arg(kFirstPositionalArg + 5),
			Arg(kFirstPositionalArg + 6),
			Arg(kFirstPositionalArg + 7)
		});
		Generate(args, true, std_out);
	}),
	CLI::MakeTask("run", &Run),
	CLI::MakeTask("unset-secret", &UnsetSecret),
	CLI::MakeTask("set-secret", &SetSecret),
	CLI::MakeTask("get-secret", &GetSecret),
	CLI::MakeTask("touch", [](const Data::PropertySet & args, System::FileHandle &)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		auto path = CLI::GetFilename(args, "value", true);
		Require(System::SetFileTime(path, System::GetTime()), "could not update file timestamps", path);
	}),
	CLI::MakeTask("build-resources", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path"), Arg(kFirstPositionalArg) });
		Float progress = 0.0f;

		BuildResources(GetPathArgument(args, true, "resources.xml"), progress);
	}),
	CLI::MakeTask("build-plist", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, 
		{
			RequiredArg("target"),
			RequiredArg("output"),
			Arg("product"),
			Arg("executable"),
			Arg("bundle_id"),
			Arg("version"),
			Arg("app_store_category"),
			Arg("vendor"),
			Arg("au_components"),
			Arg("au_manufacturer"),
			Arg("min_macos"),
			Arg("min_ios")
		});
		BuildPlist(args, std_out);
	}),
	CLI::MakeTask("set", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg), Arg(kFirstPositionalArg + 1) });
		CString name = Data::GetCString(args, kFirstPositionalArg);
		auto pvalue = args.QueryProperty<Data::CStringProperty>(kFirstPositionalArg + 1);
		Require(IsVariableName(name), "expected variable", "<name> [value]");
		auto variables = Data::AcquirePropertySet(Bootstrap::global->prefs, kPersistentVariables);
		auto keymap = Data::AcquireKeyMap(variables);
		auto id = Data::RegisterKey(keymap, name);
		UnsetPersistentVariable(variables, id);
		if (!pvalue)
		{
			Data::SetBool(variables, id, true);
		}
		else if (auto idx = Search(ToView(Reflex::Detail::kFalseTrue), pvalue->value))
		{
			Data::SetBool(variables, id, idx.value == 1);
		}
		else
		{
			CString value = pvalue->value;
			auto path = DecodeUTF8(pvalue->value);
			if (File::Exists(path))
			{
				value = EncodeUTF8(ResolveAbsolutePathCase(File::CorrectStrokes(path)));
				value.SetSize(path.GetSize());	//remove trailing stroke if it didnt have one
			}
			Data::SetCString(variables, id, value);
			Data::SetKey32(variables, id, Data::RegisterKey(keymap, value));
		}
	}),
	CLI::MakeTask("get", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		auto name = Data::GetCString(args, kFirstPositionalArg);
		auto variables = GetPersistentVariables();
		if (auto variable = FindVariable(variables, name)) File::WriteLine(std_out, variable->value);
	}),
	CLI::MakeTask("unset", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { RequiredArg(kFirstPositionalArg) });
		auto name = Data::GetCString(args, kFirstPositionalArg);
		UnsetPersistentVariable(Data::AcquirePropertySet(Bootstrap::global->prefs, kPersistentVariables), name);
	}),
	CLI::MakeTask("variables", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		auto variables = GetPersistentVariables();
		Sort(variables, [](const Variable & a, const Variable & b) { return a.name < b.name; });
		for (auto & variable : variables)
		{
			File::WriteLine(std_out, Join(variable.name, '=', EncodeUTF8(variable.value)));
		}
	}),
	CLI::MakeTask("export", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path"), Arg(kFirstPositionalArg) });
		ExportState(args, std_out);
	}),
	CLI::MakeTask("import", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args, { Arg("path"), Arg(kFirstPositionalArg) });
		ImportState(args, std_out);
	}),
	CLI::MakeTask("reset", [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		Data::ResetPropertySet(Data::kPropertySetFormat, Bootstrap::global->prefs);
	}),
	CLI::MakeTask(kTasks, [](const Data::PropertySet & args, System::FileHandle & std_out)
	{
		ValidateArgs(args);
		auto tasks = Data::GetPropertySet(Bootstrap::global->prefs, kTasks);

		for (auto [address, task] : tasks->Iterate<Data::PropertySet>())
		{
			auto id = Data::GetKey(Data::GetKeyMap(tasks), address.id);
			auto commands = Data::GetCStringArray(task, "commands");
			auto directory = Data::GetWString(task, "directory");
			CString signature(id);
			for (auto & argument : GetCStrings(task, "arguments")) signature.Append(Join(" <", argument, ">"));
			File::WriteLine(std_out, Join(signature, kColourDim, " = ", Merge(commands, ' '), " @ ", EncodeUTF8(directory), kColourDefault));
		}
	}),
};

struct TaskRunner
{
	TaskRunner(const Data::PropertySet & tasks, System::FileHandle & out)
		: m_tasks(tasks)
		, m_out(out)
	{
	}

	bool Run(CString::View task_name, const Data::PropertySet & inputs)
	{
		auto id = MakeKey32(task_name);
		auto task = Data::GetPropertySet(m_tasks, id);
		Require(True(task), "unknown task", task_name);
		Require(!Search(m_active, id), "task cycle", task_name);

		Array<Variable> variables = m_variables ? m_variables.GetLast() : GetPersistentVariables();
		auto arguments = GetCStrings(task, "arguments");
		Array<CString> argument_names;
		REFLEX_LOOP(index, arguments.size)
		{
			auto & name = arguments[index];
			Require(IsVariableName(name) && !Search(argument_names, name), "invalid task argument", name);
			argument_names.Push(name);

			auto value = Data::GetCString(inputs, name);
			if (!value) value = Data::GetCString(inputs, kFirstPositionalArg + index);
			if (value) SetVariable(variables, name, ToWString(value));
			Require(FindVariable(variables, name), Join(task_name, ": missing argument"), name);
		}
		Require(!Data::GetCString(inputs, kFirstPositionalArg + arguments.size), "too many task arguments", task_name);

		auto directory = EvaluateVariableExpressions(Data::GetWString(task, "directory"), variables, kVariableSyntaxProject, {});
		Scope scope(m_active, m_variables, id, std::move(variables));
		Require(System::SetCurrentDirectory(directory), "task failed", "failed to set current directory");

		auto commands = Data::GetCStringArray(task, "commands");
		for (UInt step = 1; commands; ++step)
		{
			auto line = commands;
			if (auto pos = Search(commands, "+"))
			{
				commands = Nudge(commands, pos.value + 1);
				line.size = pos.value;
			}
			else
			{
				commands = {};
			}

			Array<CString> expanded;
			for (auto & argument : line)
			{
				expanded.Push(EncodeUTF8(EvaluateVariableExpressions(ToWString(argument), m_variables.GetLast(), kVariableSyntaxProject, {}, System::kPlatform)));
			}
			auto args = MakeArray(expanded, [](const CString & arg) { return ToView(arg); });
			if (CLI::Detail::Dispatch(args, ToView(kCommands), CLI::kFlagPrintError, m_out, this, &Fallback))
			{
				CLI::Print(m_out, CLI::kColourBrightRed, Join("Task ", task_name, " failed at step ", ToCString(step)));
				return false;
			}
		}

		return true;
	}

private:

	struct Scope
	{
		Scope(Array<Key32> & active, Array<Array<Variable>> & variables, Key32 task, Array<Variable> task_variables)
			: active(active)
			, variables(variables)
			, previous(System::GetCurrentDirectory())
		{
			active.Push(task);
			variables.Push(std::move(task_variables));
		}

		~Scope()
		{
			variables.Pop();
			active.Pop();
			System::SetCurrentDirectory(previous);
		}

		Array<Key32> & active;
		Array<Array<Variable>> & variables;
		WString previous;
	};

	static bool Fallback(void * client, ArrayView<CString::View> cmdline, Key32, const Data::PropertySet & args, System::FileHandle &)
	{
		return Cast<TaskRunner>(client)->Run(cmdline[0], args);
	}

	const Data::PropertySet & m_tasks;
	System::FileHandle & m_out;
	Array<Key32> m_active;
	Array<Array<Variable>> m_variables;
};

REFLEX_END_INTERNAL

Reflex::Output ReflexCLI::output("Reflex");

Reflex::UInt8 Reflex::System::OnStart(const ArrayView <CString::View> & cmdline)
{
#if REFLEX_DEBUG
	auto agent_args = Bootstrap::ParseCmdlineArgs(cmdline, true);
	if (Data::GetBool(agent_args, "terminate-on-assert"))
	{
		System::Detail::DebugBreak = [](const char * msg)
		{
			auto file = Make<System::FileHandle>(System::FileHandle::kStandardStreamOut);
			File::WriteLine(*file, "*** REFLEX_ASSERT ***");
			File::WriteLine(*file, msg);
			System::Detail::EnumerateStackTrace(file.Adr(), [](void * pfile, UInt frame, const void * address, const char * symbol)
			{
				auto file = Cast<System::FileHandle>(pfile);
				char scratch[256];

				File::WriteLine(*file, Reflex::Detail::FormatDebugOutput(scratch, " ", frame, address, symbol));
			});
			file->Flush(true);
			System::Detail::Terminate(1);
		};
	}
#endif

#if REFLEX_DEBUG
	REFLEX_LOCAL(void, EnumerateResources)(const WString & root, const WString & folder, Array <CString> &paths)
	{
		auto [folders, files] = File::List(Join(root, folder));
		for (auto & file : files) paths.Push(ToCString(Join(folder, file.key)));
		for (auto & child : folders) Call(root, Join(folder, child.key), paths);
	}
	REFLEX_END

	auto resources = Join(Bootstrap::Detail::ExtractProjectDir(__FILE__), L"resources/project_generator", File::kStroke);
	Array <CString> paths;
	EnumerateResources::Call(Join(resources, L"android", File::kStroke), {}, paths);
	Sort(paths, [](const CString & a, const CString & b) { return a < b; });

	Data::Archive listing;
	for (auto & path : paths) Data::WriteLine(listing, path);
	listing.Pop();
	File::Save(Join(resources, L"android_listing.txt"), listing);
#endif

	auto global = AutoRelease(Bootstrap::Global::Acquire("Reflex++", "ReflexCLI", Bootstrap::Detail::ExtractProjectDir(__FILE__)));

	auto out = Make<System::FileHandle>(System::FileHandle::kStandardOut);

	return Bootstrap::CLI::Detail::Dispatch(cmdline, ToView(ReflexCLI::kCommands), Bootstrap::CLI::kFlagPrintError, out, nullptr, [](void * client, ArrayView <CString::View> cmdline, Key32 task, const Data::PropertySet & args, System::FileHandle & out)
	{
		if (cmdline.size > 2 && cmdline[1] == "=")
		{
			auto id = cmdline[0];
			auto tasks = Data::AcquirePropertySet(Bootstrap::global->prefs, ReflexCLI::kTasks);
			Array<CString> commands = ReflexCLI::CopyOwned(Mid<true>(cmdline, 2));

			Data::RegisterKey(Data::AcquireKeyMap(*tasks), id);
			auto task = Data::AcquirePropertySet(tasks, id);
			Data::SetWString(task, "directory", System::GetCurrentDirectory());
			Data::SetCStringArray(task, "commands", commands);

			return true;
		}
		else
		{
			return ReflexCLI::TaskRunner(Data::GetPropertySet(Bootstrap::global->prefs, "tasks"), out).Run(cmdline[0], args);
		}
	});
}
