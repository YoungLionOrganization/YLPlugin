// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

#pragma once
#include <ylplugin/ylplugin.hpp>
#include <bit>
#include <set>

namespace ylp::detail {
// Shared native build-plan contract. CLI supplies its plan directory; SDK paths
// are relative to the caller's working directory, as before.
inline std::vector<Input> parse_resource_plan(const Json& rows,const std::filesystem::path& base={}) {
    auto require=[](bool ok,const std::string& why) {
        if(!ok)throw Error(Code::invalid_metadata,why);
    };
    require(rows.is_array(),"resources must be an array");
    if(rows.size()>Limits{}.records)throw Error(Code::resource_limit,"too many resources");
    std::vector<Input> inputs;
    inputs.reserve(rows.size());
    const std::set<std::string> allowed{"path","file","media","variant","key_id","alignment","compression","extraction","encryption"};
    for(const auto& row:rows) {
        require(row.is_object(),"resource must be an object");
        for(auto it=row.begin();it!=row.end();++it)
            require(allowed.contains(it.key()),"unknown resource plan field: "+it.key());
        auto str=[&](const char* field,const std::string& fallback,bool mandatory=false) {
            if(!row.contains(field)) {
                require(!mandatory,std::string("required resource field: ")+field);
                return fallback;
            }
            const auto& value=row.at(field);
            require(value.is_string(),std::string(field)+" must be a string");
            auto result=value.get<std::string>();
            require(result.find('\0')==std::string::npos,std::string(field)+" contains NUL");
            if(mandatory)require(!result.empty(),std::string(field)+" must not be empty");
            return result;
        };
        auto number=[&](const char* field,uint64_t fallback,uint64_t maximum) {
            if(!row.contains(field))return fallback;
            const auto& v=row.at(field);
            require(v.is_number_integer()&&(v.is_number_unsigned()||v.get<int64_t>()>=0),
                    std::string(field)+" must be a nonnegative integer");
            const auto n=v.get<uint64_t>();
            require(n<=maximum,std::string(field)+" out of range");
            return n;
        };
        Input in;
        in.path=str("path",{},true);
        const auto file=str("file",{},true);
        in.file=std::filesystem::path(reinterpret_cast<const char8_t*>(file.c_str()));
        if(!base.empty())in.file=base/in.file;
        in.media=str("media","application/octet-stream");
        in.variant=str("variant",{});
        in.key_id=str("key_id",{});
        const auto alignment=number("alignment",8,4096);
        require(alignment>=8&&std::has_single_bit(alignment),"alignment must be a power of two in [8,4096]");
        in.alignment=static_cast<uint32_t>(alignment);
        in.compression=static_cast<uint8_t>(number("compression",0,1));
        in.extraction=static_cast<uint8_t>(number("extraction",0,2));
        if(row.contains("encryption"))in.encryption=encryption_suite_from_json(row.at("encryption"));
        inputs.push_back(std::move(in));
    }
    return inputs;
}
} // namespace ylp::detail
