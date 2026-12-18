#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView< ::LayoutExplorer::App, ::LayoutExplorer::View >(config);

	return Bootstrap::StartApp< ::LayoutExplorer::App >
	(
		config,
		cmdline,
		"Reflex++",
		"Layout Explorer",
		{
			{ K32("layout_explorer"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
