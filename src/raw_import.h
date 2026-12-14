#pragma once
#include "raw_preview.h"
#include "raw_output.h"
#include "core.h"
#include <cwctype>
#include <cstring>
namespace comp {
inline bool isRaw(const std::filesystem::path& path){
    auto ext=path.extension().wstring();for(auto& c:ext)c=wchar_t(std::towlower(c));
    for(const auto* candidate:{L".3fr",L".ari",L".arw",L".bay",L".cap",L".cr2",L".cr3",L".crw",L".dcr",L".dcs",L".dng",L".drf",L".eip",L".erf",L".fff",L".gpr",L".iiq",L".k25",L".kdc",L".mdc",L".mef",L".mos",L".mrw",L".nef",L".nrw",L".obm",L".orf",L".pef",L".ptx",L".pxn",L".r3d",L".raf",L".raw",L".rw2",L".rwl",L".rwz",L".sr2",L".srf",L".srw",L".sti",L".x3f"})if(ext==candidate)return true;
    return false;
}
inline constexpr const wchar_t* RawFilePattern=L"*.3fr;*.ari;*.arw;*.bay;*.cap;*.cr2;*.cr3;*.crw;*.dcr;*.dcs;*.dng;*.drf;*.eip;*.erf;*.fff;*.gpr;*.iiq;*.k25;*.kdc;*.mdc;*.mef;*.mos;*.mrw;*.nef;*.nrw;*.obm;*.orf;*.pef;*.ptx;*.pxn;*.r3d;*.raf;*.raw;*.rw2;*.rwl;*.rwz;*.sr2;*.srf;*.srw;*.sti;*.x3f";
struct RawDevelopRequest {RawPreviewRequest raw;double boost=1;};
struct RawDevelopFrame {Image image;RawWhiteBalanceModel whiteBalance;bool draft=false;};
}
#include "raw_develop_worker.h"
