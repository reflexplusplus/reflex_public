#pragma once

#include "persistent_state.h"




//
//Primary API

namespace Reflex::Bootstrap
{

	class App;

}




//
//App

class Reflex::Bootstrap::App :
	public Data::PropertySet,
	public PersistentState,
	public StateMt
{
public:

	//access

	void Reset();

	bool Open(const WString & path);

	bool Save(const WString & path);

	WString::View GetFilename() const { return m_filename; }

	bool IsEdited() const { return m_edited; }



	//info

	const UInt32 magic;		//unique id for fileformat

	const AlreadyRetained <File::PersistentPropertySet> session;



protected:

	App(UInt32 magic, UInt16 chunkversion);

	void Notify(bool edited);


	virtual bool Import(const WString & path, Data::Archive::View bytes) { return false; };


	void OnReleaseData() override;



private:

	bool Open(const WString & path, Data::Archive::View bytes);

	void AttachSessionListener();

	void StoreSessionPreferences();


	WString m_filename;

	bool m_edited;

	Reference <Object> m_session_listener;

	Reference <Object> m_prefs_listener;
	
};




//
//impl

inline void Reflex::Bootstrap::App::Reset()
{
	session->Reset(File::PersistentPropertySet::kContextPreset);
}
