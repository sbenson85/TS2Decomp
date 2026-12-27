#pragma once
// The code addresses of our DirectoryListing constructor and destructor, which C++ cannot take: the persist system builds
// listings as plain locals, so a stand-in for them patches the symbols themselves.
extern "C" void DirectoryListingCtorCode();
extern "C" void DirectoryListingDtorCode();
#pragma comment(linker, "/alternatename:_DirectoryListingCtorCode=??0DirectoryListing@@QAE@PBVcRZString@@PAVcIGZPersistResourceManager@ifaces@@@Z")
#pragma comment(linker, "/alternatename:_DirectoryListingDtorCode=??1DirectoryListing@@QAE@XZ")
