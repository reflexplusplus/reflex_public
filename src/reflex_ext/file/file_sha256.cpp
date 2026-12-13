#include "reflex_ext/file/functions.h"
#include "../data/hash/sha256.h"




Reflex::Data::Archive Reflex::File::SHA256(System::FileHandle & file, UInt32 chunksize)
{
	REFLEX_ASSERT(chunksize);

	Data::Detail::SHA256State sha256;
	Data::Archive buffer(chunksize);

	while (auto bytes_read = file.Read(buffer.GetData(), chunksize))
	{
		sha256.Update({ buffer.GetData(), bytes_read });
	}

	Data::Archive digest(32);
	sha256.Finalize(ToRegion(digest));
	return digest;
}
