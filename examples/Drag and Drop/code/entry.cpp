#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView<::DragAndDrop::App,::DragAndDrop::View>(config);

	return Bootstrap::StartApp<::DragAndDrop::App>
	(
		config,
		cmdline,
		"Reflex++",
		"Drag And Drop",
		{
			{ K32("DragAndDrop"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
