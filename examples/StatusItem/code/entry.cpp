#include "app.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	//no Bootstrap::PublishAppView: without a primary application view the framework runs this as an accessory app

	return Bootstrap::StartApp<::StatusItemExample::App>
	(
		config,
		cmdline,
		"Reflex++",
		"Status Item",
		{
			{ K32("StatusItem"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
