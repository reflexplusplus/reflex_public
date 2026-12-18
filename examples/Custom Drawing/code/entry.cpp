#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView<::CustomDrawing::App,::CustomDrawing::View>(config);

	return Bootstrap::StartApp<::CustomDrawing::App>
	(
		config,
		cmdline,
		"Reflex++",
		"Custom Drawing",
		{
			{ K32("CustomDrawing"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
