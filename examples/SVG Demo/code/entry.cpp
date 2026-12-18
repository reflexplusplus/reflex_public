#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView<::SVGDemo::App,::SVGDemo::View>(config);
		
	return Bootstrap::StartApp<::SVGDemo::App>
	(
		config,
		cmdline,
		"Reflex++",
		"SVG Demo",
		{
			{ K32("SVGDemo"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
