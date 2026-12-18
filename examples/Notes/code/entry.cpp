#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView< ::Notes::App, ::Notes::View >(config);
	
	return Bootstrap::StartApp< ::Notes::App >
	(
		config,
		cmdline,
		"Reflex++",
		"Notes",
		{
			{ K32("Notes"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
