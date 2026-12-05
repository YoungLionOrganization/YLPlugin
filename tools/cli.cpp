// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

#include <ylplugin/ylplugin.hpp>
#include <ylplugin/ylplugin.h>
#include <ylplugin/presentation.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <csignal>
#include <openssl/crypto.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
using namespace ylp;
volatile std::sig_atomic_t interrupted=0;
void interrupt_handler(int) { interrupted=1; }
Cancel cancellation=[] { return interrupted!=0; };
struct Args {
    std::string command; std::vector<std::string> positional;
    std::map<std::string,std::string> options; std::set<std::string> flags;
    explicit Args(int argc,char** argv) {
        const std::set<std::string> boolean={"--json","--help","--drop-signature","--no-presentation"};
        const std::set<std::string> valued={"--manifest","--root","--output","--plan","--compression","--host","--key-file",
            "--key-id","--public-key","--private-key","--resource","--target","--os","--arch","--abi","--project-root","--presentation-plan","--asset","--encryption"};
        for(int i=1;i<argc;++i) {
            std::string a=argv[i];
            if(boolean.contains(a)) { flags.insert(a); continue; }
            if(a.starts_with("--")&&a!="--version") {
                if(!valued.contains(a)||i+1>=argc) throw Error(Code::invalid_metadata,"unknown option or missing value: "+a);
                if(!options.emplace(a,argv[++i]).second) throw Error(Code::invalid_metadata,"duplicate option: "+a);
            } else if(command.empty()) command=a; else positional.push_back(a);
        }
    }
    std::string option(const std::string& key,const std::string& fallback={}) const { auto i=options.find(key);return i==options.end()?fallback:i->second; }
    std::string required(const std::string& key) const { auto s=option(key);if(s.empty()) throw Error(Code::invalid_metadata,"required option: "+key);return s; }
    std::string input() const { if(positional.size()!=1) throw Error(Code::invalid_metadata,"exactly one input package/file required");return positional[0]; }
};
std::filesystem::path fs(const std::string& value) {
    if(value.find('\0')!=std::string::npos)throw Error(Code::invalid_metadata,"NUL in filesystem path");
    return std::filesystem::path(reinterpret_cast<const char8_t*>(value.c_str()));
}
Bytes load(const std::filesystem::path& path,uint64_t maximum=16*1024*1024) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)throw Error(Code::io,"cannot open input file");
    auto n=f.tellg();if(n<0||static_cast<uint64_t>(n)>maximum)throw Error(Code::resource_limit,"input exceeds CLI limit");
    Bytes out(static_cast<size_t>(n)); f.seekg(0); if(!out.empty())f.read(reinterpret_cast<char*>(out.data()),n);
    if(!f)throw Error(Code::io,"short CLI file read");return out;
}
Bytes load(const std::string& path,uint64_t maximum=16*1024*1024) {return load(fs(path),maximum);}
std::string text(const std::filesystem::path& path) { auto bytes=load(path);return {bytes.begin(),bytes.end()}; }
std::string text(const std::string& path) {return text(fs(path));}
struct Secret {
    Bytes bytes;
    ~Secret() { if(!bytes.empty()) OPENSSL_cleanse(bytes.data(),bytes.size()); }
};
KeyProvider key_provider(const Args& args,std::shared_ptr<Secret>& secret) {
    if(args.option("--key-file").empty())return {};
    auto id=args.required("--key-id");secret=std::make_shared<Secret>();secret->bytes=load(args.option("--key-file"),32);
    if(secret->bytes.size()!=32)throw Error(Code::invalid_metadata,"--key-file must contain exactly 32 raw bytes");
    return [secret,id](const std::string& wanted,std::array<uint8_t,32>& out){if(wanted!=id)return false;std::copy(secret->bytes.begin(),secret->bytes.end(),out.begin());return true;};
}
TrustProvider trust_provider(const Args& args) {
    if(args.option("--public-key").empty())return {};
    auto id=args.required("--key-id"),pem=text(args.option("--public-key"));
    std::unique_ptr<BIO,decltype(&BIO_free)> bio(BIO_new_mem_buf(pem.data(),static_cast<int>(pem.size())),BIO_free);
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> key(PEM_read_bio_PUBKEY(bio.get(),nullptr,nullptr,nullptr),EVP_PKEY_free);
    std::array<uint8_t,32> pub{};size_t n=32;
    if(!key||!EVP_PKEY_is_a(key.get(),"ED25519")||EVP_PKEY_get_raw_public_key(key.get(),pub.data(),&n)!=1||n!=32)throw Error(Code::invalid_signature,"Ed25519 public PEM required");
    return [id,pub](const std::string& wanted,std::array<uint8_t,32>& out){if(wanted!=id)return false;out=pub;return true;};
}
std::vector<Input> plan(const Args& a) {
    std::vector<Input> inputs;
    if(!a.option("--plan").empty()) {
        if(a.options.contains("--encryption"))throw Error(Code::invalid_metadata,"use per-resource encryption selectors in --plan");
        auto path=std::filesystem::absolute(fs(a.option("--plan")));auto j=Json::parse(text(path));
        for(const auto& r:j.at("resources")) {
            Input in;in.path=r.at("path").get<std::string>();in.file=path.parent_path()/fs(r.at("file").get<std::string>());
            in.media=r.value("media",std::string("application/octet-stream"));in.variant=r.value("variant",std::string());
            in.key_id=r.value("key_id",std::string());in.alignment=r.value("alignment",uint32_t(8));
            if(r.contains("encryption"))in.encryption=encryption_suite_from_json(r.at("encryption"));
            auto c=r.value("compression",0),e=r.value("extraction",0);
            if(c<0||c>1||e<0||e>2)throw Error(Code::invalid_metadata,"invalid codec/extraction value");
            in.compression=static_cast<uint8_t>(c);in.extraction=static_cast<uint8_t>(e);inputs.push_back(std::move(in));
        }
    } else {
        auto root=std::filesystem::path(reinterpret_cast<const char8_t*>(a.required("--root").c_str()));
        auto codec=a.option("--compression","store");if(codec!="store"&&codec!="zstd")throw Error(Code::unsupported,"compression must be store or zstd");
        for(const auto& file:std::filesystem::recursive_directory_iterator(root)) {
            if(file.is_symlink())throw Error(Code::permission,"builder does not follow symlinks");
            if(file.is_directory())continue;
            if(!file.is_regular_file())throw Error(Code::permission,"non-regular builder input");
            Input in;in.file=file.path();auto relative=std::filesystem::relative(file.path(),root).generic_u8string();
            in.path={reinterpret_cast<const char*>(relative.data()),relative.size()};
            in.compression=(codec=="zstd"&&file.path().extension()!=".rcc")?1:0;
            if(file.path().extension()==".rcc")in.media="application/x-qt-resource";
            if(!a.option("--key-file").empty())in.key_id=a.required("--key-id");
            if(a.options.contains("--encryption"))in.encryption=encryption_suite_from_json(a.option("--encryption"));
            inputs.push_back(std::move(in));
        }
    }
    return inputs;
}
std::string generic_path(const std::filesystem::path& path) {
    auto u=path.generic_u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};
}
std::string ascii_lower(std::string name) {
    for(auto& ch:name)if(ch>='A'&&ch<='Z')ch=static_cast<char>(ch-'A'+'a');
    return name;
}
bool linked_path(const std::filesystem::path& path,const std::filesystem::file_status& status) {
    if(std::filesystem::is_symlink(status))return true;
#ifdef _WIN32
    const auto attributes=GetFileAttributesW(path.c_str());
    return attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
#else
    (void)path;return false;
#endif
}
std::optional<PresentationCatalog> detect_presentation(const Args& args,std::vector<Input>& inputs,Json& report) {
    const auto project=args.option("--project-root"),config=args.option("--presentation-plan");
    if(args.flags.contains("--no-presentation")) {
        if(!config.empty())throw Error(Code::invalid_metadata,"--no-presentation conflicts with --presentation-plan");
        return std::nullopt;
    }
    if(project.empty()) {
        if(!config.empty())throw Error(Code::invalid_metadata,"--presentation-plan requires --project-root");
        return std::nullopt;
    }
    const auto root=std::filesystem::canonical(fs(project));
    if(!std::filesystem::is_directory(root))throw Error(Code::io,"project root must be a directory");
    const std::map<std::string,std::vector<std::string>> conventional={
        {"icon",{"icon.png","icon.webp","icon.jpg","icon.jpeg","logo.png","logo.webp","logo.jpg","logo.jpeg"}},
        {"readme",{"README.md","README.markdown","README.txt","README"}},
        {"license",{"LICENSE","LICENSE.md","LICENSE.txt","LICENCE","LICENCE.md","LICENCE.txt","COPYING","COPYING.md","COPYING.txt"}},
        {"contributing",{"CONTRIBUTING.md","CONTRIBUTING.txt","CONTRIBUTING"}},
        {"security",{"SECURITY.md","SECURITY.txt","SECURITY"}},
        {"code_of_conduct",{"CODE_OF_CONDUCT.md","CODE_OF_CONDUCT.txt","CODE_OF_CONDUCT"}},
        {"changelog",{"CHANGELOG.md","CHANGELOG.txt","CHANGELOG"}},
        {"notice",{"NOTICE","NOTICE.md","NOTICE.txt"}}
    };
    Json overrides=Json::object();
    if(!config.empty())overrides=Json::parse(text(config));
    if(!overrides.is_object())throw Error(Code::invalid_metadata,"presentation plan must be a role-to-path object");
    for(auto it=overrides.begin();it!=overrides.end();++it)
        if(!conventional.contains(it.key()))throw Error(Code::invalid_metadata,"unknown presentation role: "+it.key());
    auto selected=[&](const std::string& relative,bool required)->std::optional<std::filesystem::path>{
        if(relative.empty()||relative.find('\\')!=std::string::npos||relative.find(':')!=std::string::npos)
            throw Error(Code::invalid_metadata,"unsafe presentation input path");
        auto rel=fs(relative);
        if(rel.is_absolute()||rel.has_root_path())throw Error(Code::invalid_metadata,"presentation path must be relative");
        auto candidate=root/rel,current=root;
        for(const auto& part:rel) {
            if(part.empty()||part=="."||part=="..")throw Error(Code::invalid_metadata,"unsafe presentation path component");
            current/=part;
            auto status=std::filesystem::symlink_status(current);
            if(linked_path(current,status))throw Error(Code::permission,"presentation input link rejected");
            if(!std::filesystem::exists(status)) {
                if(required)throw Error(Code::io,"explicit presentation input missing: "+relative);
                return std::nullopt;
            }
        }
        if(!std::filesystem::is_regular_file(candidate))throw Error(Code::permission,"presentation input must be a regular file");
        const auto canonical=std::filesystem::canonical(candidate);
        const auto relative_check=canonical.lexically_relative(root);
        if(relative_check.empty()||relative_check.is_absolute()||*relative_check.begin()=="..")
            throw Error(Code::permission,"presentation input outside project root");
        return canonical;
    };
    // Cache bounded directory listings only for the explicitly named search locations.
    std::map<std::string,std::map<std::string,std::vector<std::string>>> listings;
    auto lookup=[&](const std::string& directory,const std::string& name)->std::optional<std::filesystem::path>{
        if(!listings.contains(directory)) {
            auto& list=listings[directory];
            const auto dir=directory.empty()?root:root/fs(directory);
            auto status=std::filesystem::symlink_status(dir);
            if(linked_path(dir,status))throw Error(Code::permission,"presentation search directory link rejected");
            if(std::filesystem::exists(status)&&std::filesystem::is_directory(status)) {
                size_t count=0;
                for(const auto& entry:std::filesystem::directory_iterator(dir)) {
                    if(++count>16384)throw Error(Code::resource_limit,"presentation search directory entry limit exceeded");
                    auto filename=generic_path(entry.path().filename());
                    list[ascii_lower(filename)].push_back(std::move(filename));
                }
            }
        }
        const auto& list=listings.at(directory);
        auto match=list.find(ascii_lower(name));
        if(match==list.end())return std::nullopt;
        if(match->second.size()!=1)throw Error(Code::invalid_metadata,"ambiguous case-aliased presentation filename: "+name);
        return selected(directory.empty()?match->second.front():directory+"/"+match->second.front(),true);
    };
    PresentationCatalog catalog;catalog.version="1.0";
    struct Choice {std::filesystem::path file;std::string resource;};
    auto add=[&](const std::string& role,const std::string& id,const Choice& choice) {
        const auto& file=choice.file;
        PresentationAsset asset;asset.role=role;asset.id=id;
        auto ext=ascii_lower(generic_path(file.extension()));
        if(role=="icon") {
            if(ext==".png"){asset.format="png";asset.media_type="image/png";}
            else if(ext==".webp"){asset.format="webp";asset.media_type="image/webp";}
            else if(ext==".jpg"||ext==".jpeg"){asset.format="jpeg";asset.media_type="image/jpeg";}
            else throw Error(Code::invalid_metadata,"unsupported presentation icon format");
        } else {
            asset.encoding="utf-8";asset.format=(ext==".md"||ext==".markdown")?"markdown":"text";
            asset.media_type=asset.format=="markdown"?"text/markdown":"text/plain";
        }
        auto it=std::find_if(inputs.begin(),inputs.end(),[&](const Input& in){
            return (choice.resource.empty()||in.path==choice.resource)&&std::filesystem::equivalent(in.file,file);
        });
        if(it!=inputs.end()) {
            if(it->compression||!it->key_id.empty()||!it->variant.empty()||it->extraction==2||
                (it->media!="application/octet-stream"&&it->media!=asset.media_type))
                throw Error(Code::invalid_metadata,"resource policy conflicts with public store presentation; use an explicit plan");
            it->media=asset.media_type;asset.resource=it->path;
        } else {
            Input in;in.file=file;in.media=asset.media_type;
            in.path=choice.resource.empty()?"presentation/"+generic_path(std::filesystem::relative(file,root)):choice.resource;
            if(!safe_path(in.path))throw Error(Code::invalid_metadata,"presentation package path must be portable; specify resource mapping");
            asset.resource=in.path;inputs.push_back(std::move(in));
        }
        report["selected"].push_back({{"id",id},{"role",role},{"resource",asset.resource},{"source",generic_path(std::filesystem::relative(file,root))}});
        catalog.assets.push_back(std::move(asset));
    };
    for(const auto& [role,names]:conventional) {
        std::vector<Choice> files;
        if(overrides.contains(role)) {
            const auto& value=overrides.at(role);
            if(value.is_null())continue;
            auto explicit_choice=[&](const Json& item){
                if(item.is_string())return Choice{*selected(item.get<std::string>(),true),{}};
                if(!item.is_object()||!item.contains("source")||item.size()>(item.contains("resource")?2u:1u))
                    throw Error(Code::invalid_metadata,"invalid presentation source mapping");
                auto resource=item.value("resource",std::string());
                if(!resource.empty()&&!safe_path(resource))throw Error(Code::invalid_metadata,"unsafe presentation package path");
                return Choice{*selected(item.at("source").get<std::string>(),true),std::move(resource)};
            };
            if(value.is_array())for(const auto& item:value)files.push_back(explicit_choice(item));
            else files.push_back(explicit_choice(value));
        } else {
            const std::vector<std::string> dirs=role=="icon"?std::vector<std::string>{"","assets","icons",".github"}:
                                                               std::vector<std::string>{"",".github","docs"};
            for(const auto& dir:dirs)for(const auto& name:names)if(auto file=lookup(dir,name)) {
                if(files.empty())files.push_back({*file,{}});
                else if(role=="license"&&ascii_lower(generic_path(file->filename())).starts_with("copying")&&
                        std::none_of(files.begin(),files.end(),[&](const Choice& existing){
                            return ascii_lower(generic_path(existing.file.filename())).starts_with("copying");
                        }))files.push_back({*file,{}});
                else report["skipped"].push_back({{"role",role},{"source",generic_path(std::filesystem::relative(*file,root))}});
            }
        }
        for(size_t i=0;i<files.size();++i) {
            auto id=i?role+"-"+std::to_string(i+1):role;
            add(role,id,files[i]);
            if(!i)catalog.primary[role]=id;
        }
    }
    if(catalog.assets.empty())return std::nullopt;
    return catalog;
}
void export_asset(const std::filesystem::path& destination,const Bytes& bytes) {
    // Use a unique staging directory and publish through a non-replacing hard link.
    std::array<uint8_t,16> random{};
    if(RAND_bytes(random.data(),16)!=1)throw Error(Code::io,"RNG failed");
    auto stage=destination.parent_path()/(".ylplugin-asset-"+hex(random));
    if(!std::filesystem::create_directory(stage))throw Error(Code::io,"cannot create asset staging");
    struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{stage};
    std::filesystem::permissions(stage,std::filesystem::perms::owner_all,std::filesystem::perm_options::replace);
    auto file=stage/"asset";std::ofstream out(file,std::ios::binary);
    if(!bytes.empty())out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    out.close();if(!out)throw Error(Code::io,"asset write failed");
    if(cancellation())throw Error(Code::cancelled,"operation cancelled");
    std::error_code ec;std::filesystem::create_hard_link(file,destination,ec);
    if(ec)throw Error(Code::io,"cannot publish asset without replacement: "+ec.message());
}
void help() {
    std::cout<<"YLPlugin "<<ylp_version()<<" (experimental)\n"
      "ylplugin --version\n"
      "ylplugin metadata FILE [--json] (header + YLSpec only; unverified discovery)\n"
      "ylplugin create --manifest plugin.ylspec (--root resources | --plan resources.json) --output package.ylplugin\n"
      "  [--project-root DIR [--presentation-plan roles.json] | --no-presentation]\n"
      "  [--encryption SUITE --key-id ID --key-file raw32bytes]\n"
      "ylplugin encryption-suites [--json] (reports available native providers)\n"
      "ylplugin presentation FILE [--json]\n"
      "ylplugin asset FILE --asset ID --output NEW_FILE [--json]\n"
      "ylplugin presentation-check FILE [--json]\n"
      "ylplugin inspect|list|validate FILE [--json]\n"
      "ylplugin check FILE --host host.json [--target ID] [--os OS --arch ARCH --abi ABI]\n"
      "ylplugin extract FILE --output NEW_DIRECTORY [--resource PATH]\n"
      "ylplugin convert legacy.rcc --manifest plugin.ylspec --output package.ylplugin [--resource game.rcc]\n"
      "ylplugin sign FILE --output SIGNED --key-id ID --private-key ed25519.pem\n"
      "ylplugin verify FILE --key-id ID --public-key ed25519-public.pem\n"
      "ylplugin encrypt FILE --output ENCRYPTED --key-id ID --key-file raw32bytes [--drop-signature]\n"
      "validate/check/extract accept --key-id ID --key-file raw32bytes. check accepts verify options.\n"
      "All outputs must be new. No command executes plugin code.\n";
}
int run(const Args& a) {
    if(a.command.empty()||a.flags.contains("--help")){help();return 0;}
    if(a.command=="--version") {std::cout<<ylp_version()<<"\n";return 0;}
    bool machine=a.flags.contains("--json");
    auto print=[&](const Json& j){std::cout<<j.dump(machine?-1:2)<<'\n';};
    if(a.command=="encryption-suites"){print(encryption_suites());return 0;}
    if(a.command=="metadata") {
        const auto input=a.input();
        auto metadata=read_metadata(fs(input));
        if(machine)print({{"scope","metadata-only"},{"integrity_status","UNVERIFIED"},{"metadata",metadata}});
        else std::cout<<metadata;
        return 0;
    }
    if(a.command=="presentation"||a.command=="asset") {
        PresentationDiscovery discovery(fs(a.input()),{},{},cancellation);
        if(a.command=="presentation")print(presentation_json(discovery.catalog()));
        else {
            auto bytes=discovery.read(a.required("--asset"),cancellation);
            export_asset(fs(a.required("--output")),bytes);
            print({{"status","EXPORTED"},{"integrity_status","HASH_VERIFIED"},{"publisher_status","UNVERIFIED"},{"size",bytes.size()}});
        }
        return 0;
    }
    if(a.options.contains("--encryption")&&a.command!="create"&&a.command!="convert"&&a.command!="encrypt")throw Error(Code::invalid_metadata,"--encryption requires create, convert or encrypt");
    std::shared_ptr<Secret> secret;auto keys=key_provider(a,secret);
    if(a.command=="create"||a.command=="convert") {
        auto manifest=text(a.required("--manifest"));std::vector<Input> inputs;
        if(a.command=="create")inputs=plan(a);
        else {
            auto file=a.input();auto head=load(file,64*1024*1024);
            if(head.size()<20||std::string(head.begin(),head.begin()+4)!="qres")throw Error(Code::invalid_metadata,"input is not an RCC file");
            std::string resource=a.option("--resource");
            if(resource.empty()) {
                yl_document* raw=nullptr;yl_error err{};
                if(yl_parse(manifest.data(),manifest.size(),nullptr,&raw,&err)!=YL_OK)throw Error(Code::invalid_metadata,err.message);
                std::unique_ptr<yl_document,decltype(&yl_document_free)> doc(raw,yl_document_free);auto m=validate_profile(doc.get());
                std::set<std::string> names;for(const auto& e:m.entrypoints)names.insert(e.resource);
                if(names.size()!=1)throw Error(Code::invalid_metadata,"convert requires one shared resource or explicit --resource");resource=*names.begin();
            }
            Input in;in.file=fs(file);in.path=resource;in.media="application/x-qt-resource";
            if(keys)in.key_id=a.required("--key-id");
            if(a.options.contains("--encryption"))in.encryption=encryption_suite_from_json(a.option("--encryption"));
            inputs.push_back(std::move(in));
        }
        BuildOptions options;options.keys=keys;options.cancel=cancellation;
        Json presentation_report={{"selected",Json::array()},{"skipped",Json::array()}};
        auto catalog=detect_presentation(a,inputs,presentation_report);
        if(catalog)create_presented(fs(a.required("--output")),manifest,std::move(inputs),std::move(*catalog),options);
        else create(fs(a.required("--output")),manifest,std::move(inputs),options);
        Json result={{"status","CREATED"},{"output",a.required("--output")}};
        if(!a.option("--project-root").empty())result["presentation"]=std::move(presentation_report);
        print(result);return 0;
    }
    Package p(fs(a.input()));
    if(a.command=="inspect")print(p.inspect());
    else if(a.command=="list")print(p.inspect().at("resources"));
    else if(a.command=="presentation-check") {check_presentation_toc(p);print({{"status","CATALOG_TOC_CONSISTENT"},{"publisher_status","UNVERIFIED"}});}
    else if(a.command=="validate") {p.validate(keys,cancellation);print({{"status","VALID"},{"signature_status",p.signed_package()?"UNVERIFIED":"UNSIGNED"}});}
    else if(a.command=="verify") {p.verify(trust_provider(a),cancellation);print({{"status","VALID"},{"key_id",p.signing_key_id()}});}
    else if(a.command=="check") {
        auto host=Json::parse(text(a.required("--host")));
        for(const auto* key:{"os","arch","abi"})if(!a.option(std::string("--")+key).empty())host[key]=a.option(std::string("--")+key);
        if(!a.option("--target").empty())host["target"]=a.option("--target");
        auto h=host_from_json(host);h.keys=keys;h.trust=trust_provider(a);h.cancel=cancellation;auto result=preflight(p,h);print(result);return result.at("status")=="SUPPORTED"?0:4;
    } else if(a.command=="extract") {
        std::vector<std::string> selected;if(!a.option("--resource").empty())selected.push_back(a.option("--resource"));
        p.extract(fs(a.required("--output")),selected,keys,cancellation);print({{"status","EXTRACTED"},{"output",a.required("--output")}});
    } else if(a.command=="sign") {
        Secret pem;pem.bytes=load(a.required("--private-key"));sign(fs(a.input()),fs(a.required("--output")),a.required("--key-id"),pem.bytes,cancellation);
        print({{"status","SIGNED"},{"output",a.required("--output")}});
    } else if(a.command=="encrypt") {
        if(!keys)throw Error(Code::needs_license,"encrypt requires --key-file and --key-id");
        if(a.options.contains("--encryption")&&encryption_suite_from_json(a.option("--encryption"))==EncryptionSuite::none)throw Error(Code::invalid_metadata,"encrypt requires an authenticated encryption suite");
        if(p.signed_package()&&!a.flags.contains("--drop-signature"))throw Error(Code::permission,"encryption changes signed bytes; explicitly pass --drop-signature and sign the result again");
        for(const auto& r:p.resources())if(r.encryption)throw Error(Code::unsupported,"CLI encrypt accepts plaintext input only; use core providers to rekey");
        std::array<uint8_t,16> random{};if(RAND_bytes(random.data(),16)!=1)throw Error(Code::io,"RNG failed");
        auto root=fs(a.required("--output")).parent_path()/(".ylplugin-encrypt-"+hex(random));
        if(!std::filesystem::create_directory(root))throw Error(Code::io,"cannot create encryption staging");
        struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};
        std::filesystem::permissions(root,std::filesystem::perms::owner_all,std::filesystem::perm_options::replace);
        auto catalog=parse_presentation_catalog(p.document());check_presentation_toc(p);
        std::set<std::string> public_paths;
        if(catalog)for(const auto& asset:catalog->assets)public_paths.insert(asset.resource);
        std::vector<Input> inputs;size_t i=0;
        for(const auto& r:p.resources()) {
            auto bytes=p.read(r.path,{},cancellation);auto file=root/std::to_string(i++);std::ofstream f(file,std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));f.close();if(!f)throw Error(Code::io,"encryption staging write failed");
            Input in;in.path=r.path;in.file=file;in.media=r.media;in.variant=r.variant;in.compression=r.compression;
            in.extraction=r.extraction;in.alignment=r.alignment;
            if(!public_paths.contains(r.path)) {
                in.key_id=a.required("--key-id");
                if(a.options.contains("--encryption"))in.encryption=encryption_suite_from_json(a.option("--encryption"));
            }
            inputs.push_back(std::move(in));
        }
        BuildOptions options;options.keys=keys;options.cancel=cancellation;create(fs(a.required("--output")),p.metadata_text(),std::move(inputs),options);
        print({{"status","ENCRYPTED"},{"output",a.required("--output")},{"signature_status","UNSIGNED"}});
    } else throw Error(Code::unsupported,"unknown command: "+a.command);
    return 0;
}
}
int cli_main(int argc,char** argv) {
    std::signal(SIGINT,interrupt_handler);std::signal(SIGTERM,interrupt_handler);
    bool machine=false;for(int i=1;i<argc;++i)if(std::string(argv[i])=="--json")machine=true;
    try {return run(Args(argc,argv));}
    catch(const ylp::Error& e) {
        int exit=e.code==ylp::Code::invalid_signature||e.code==ylp::Code::integrity?5:e.code==ylp::Code::needs_license?6:
            e.code==ylp::Code::io?7:e.code==ylp::Code::cancelled?8:e.code==ylp::Code::unsupported?9:3;
        if(machine)std::cerr<<ylp::Json({{"error",e.what()},{"code",static_cast<int>(e.code)},{"exit_code",exit}}).dump()<<'\n';
        else std::cerr<<"ylplugin: "<<e.what()<<'\n';return exit;
    } catch(const std::exception& e) {
        if(machine)std::cerr<<ylp::Json({{"error",e.what()},{"exit_code",3}}).dump()<<'\n';else std::cerr<<"ylplugin: "<<e.what()<<'\n';return 3;
    }
}

#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
    std::vector<std::string> arguments;
    for(int i=0;i<argc;++i) {
        int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[i],-1,nullptr,0,nullptr,nullptr);
        if(size<=0){std::cerr<<"ylplugin: invalid Unicode argument\n";return 3;}
        std::string value(static_cast<size_t>(size),'\0');
        if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[i],-1,value.data(),size,nullptr,nullptr))return 3;
        value.pop_back();arguments.push_back(std::move(value));
    }
    std::vector<char*> pointers;for(auto& value:arguments)pointers.push_back(value.data());
    return cli_main(argc,pointers.data());
}
#else
int main(int argc,char** argv) {return cli_main(argc,argv);}
#endif
