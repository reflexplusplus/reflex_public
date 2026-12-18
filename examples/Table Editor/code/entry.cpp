#include "app.h"
#include "view.h"




//
//entrypoint

Reflex::Unretained <Reflex::Object> Reflex::System::App::OnStart(const ArrayView <CString::View> & cmdline, Configuration & config)
{
	Bootstrap::PublishAppView< ::TableEditor::App, ::TableEditor::View >(config);

	return Bootstrap::StartApp< ::TableEditor::App >
	(
		config,
		cmdline,
		"Reflex++",
		"Table Editor",
		{
			{ K32("TableEditor"), L"resources/" },
			{ K32("Common"), L"../common/resources/" }
		},
		__FILE__
	);
}
