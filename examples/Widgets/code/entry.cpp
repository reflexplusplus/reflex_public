#include "app.h"
#include "view.h"

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView<::Widgets::App,::Widgets::View>(config);

	return Bootstrap::StartApp<::Widgets::App>
	(
		config, cmdline, "Reflex++", "Widgets",
		{
			{ K32("Widgets"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
