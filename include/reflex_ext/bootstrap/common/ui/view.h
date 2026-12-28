#pragma once

#include "[require].h"
#include "../app.h"




//
//Primary API

namespace Reflex::Bootstrap
{

	class View; 

}




//
//View

class Reflex::Bootstrap::View : 
	public GLX::Object,
	public PersistentState
{
public:

	REFLEX_OBJECT(Bootstrap::View, GLX::Object);



	//lifetime

	View(App & app, UInt16 chunk_version, WString::View stylesheet_path, bool resizable) : View(app, app.session, MakeKey32("bootstrap.view"), chunk_version, stylesheet_path, resizable) {}

	template <bool MT> View(ChangeCount <MT> & state, File::PersistentPropertySet & session, Key32 chunk_id, UInt16 chunk_version, WString::View stylesheet_path, bool resizable);



protected:

	//PersistentState callbacks

	virtual void OnResetState(Key32 context) = 0;

	virtual void OnRestoreState(Data::Archive::View & stream, Key32 context) = 0;

	virtual void OnStoreState(Data::Archive & stream) const = 0;


	//GLX::Object callbacks

	virtual void OnClock(Float delta) override;

	virtual void OnAttachWindow() override;

	virtual void OnDetachWindow() override;

	virtual bool OnEvent(GLX::Object & source, GLX::Event & e) override;



private:

	View(File::PersistentPropertySet & session, Key32 chunk_id, UInt16 chunk_version, WString::View stylesheet_path, bool resizable);

	void OnReset(Key32 context) final;

	void OnRestore(Data::Archive::View & stream, Key32 context) final;

	void OnStore(Data::Archive & stream) const final;


	Reference <Reflex::Object> m_prefs_listener;

	WString m_stylesheet_path;

	Detail::Monitor m_monitor;
};




//
//impl

template <bool MT> inline Reflex::Bootstrap::View::View(ChangeCount <MT> & state, File::PersistentPropertySet & session, Key32 chunk_id, UInt16 chunk_version, WString::View stylesheet_path, bool resizable)
	: View(session, chunk_id, chunk_version, stylesheet_path, resizable)
{
	m_monitor.Connect(state);
	m_monitor.Poll();	//restoring the view requests the initial update
}
