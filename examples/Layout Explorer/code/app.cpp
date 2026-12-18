#include "app.h"

namespace LayoutExplorer { namespace {

struct AppImpl : public App
{
	static constexpr UInt16 kChunkVersion = 1;

	AppImpl()
		: App(K32("layout_explorer"), kChunkVersion)
	{
		File::ResourcePool::Lock lock(Bootstrap::global->resourcepool);
		auto bytes = File::Open(lock.lock, L":res:layout_explorer/presets.cfg");
		auto config = Data::DecodePropertySet(Data::kPropertySheetFormat, bytes);
		m_presets = Data::AcquirePropertySetArray(config, "presets");
	}

	AlreadyRetained<Data::PropertySet> GetRoot() override { return m_root; }
	UInt GetNumPresets() const override { return m_presets->value.GetSize(); }
	Idx GetPreset() const override { return m_preset; }

	WString GetPresetName(UInt idx) const override
	{
		return ToWString(Data::GetCString(*m_presets->value[idx], "name"));
	}

	void LoadPreset(UInt idx) override
	{
		auto layout = Data::GetPropertySet(*m_presets->value[idx], "layout");
		m_root = Make<Data::PropertySet>(Data::CopyPropertySet(Data::kPropertySetFormat, layout));
		m_preset = idx;
	}

	void OnReset(Key32) override
	{
		m_root = Make<Data::PropertySet>();
		Data::SetInt32(*m_root, "padding", 16);
		m_preset = kInvalidIdx;
	}

	void OnRestore(Data::Archive::View & stream, Key32) override
	{
		// Version 1 reserves zero for the former Empty preset.
		auto preset = Data::Deserialize<UInt>(stream);
		m_preset = preset ? Idx(preset - 1) : kInvalidIdx;
		m_root = Make<Data::PropertySet>();
		Data::DeserializePropertySet(stream, Data::kPropertySetFormat, *m_root);
	}

	bool OnImport(UInt16, Data::Archive::View &, Key32) override { return false; }

	void OnStore(Data::Archive & stream) const override
	{
		Data::Serialize(stream, m_preset ? m_preset.value + 1 : 0u);
		Data::SerializePropertySet(stream, Data::kPropertySetFormat, *m_root);
	}

	Retained<Data::PropertySetArray> m_presets;
	Retained<Data::PropertySet> m_root;
	Idx m_preset;
};

} }

Reflex::Output LayoutExplorer::output("Layout Explorer");

Reflex::Unretained<LayoutExplorer::App> LayoutExplorer::App::Create()
{
	return New<AppImpl>();
}
