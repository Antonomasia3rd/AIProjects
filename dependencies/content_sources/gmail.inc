#pragma once
// Bounded read-only Gmail inbox data. Uses purpose-bound shared Google OAuth,
// but never Calendar endpoints/grants or message bodies/attachments/remote art.
#include "gmail_model.h"
#include "google_calendar.inc"
namespace aip { namespace gmail {
using Hooks=aip::google_calendar::Hooks;using Session=aip::google_calendar::Session;using Cancel=aip::google_calendar::Cancel;
namespace detail {
namespace google=aip::google_calendar::detail;
inline std::wstring MailError(std::wstring error){
    const auto isWordBoundary=[&](std::size_t index,bool before){
        if(before?index==0:index>=error.size())return true;
        const wchar_t c=error[before?index-1:index];
        if(c==L' '||c==L'\t'||c==L'\r'||c==L'\n'||c==L','||c==L';'||c==L'!'||c==L'?'||c==L'('||c==L')'||c==L'"'||c==L'\'')return true;
        if(!before&&c==L'.')return index+1>=error.size()||error[index+1]==L' '||error[index+1]==L'\r'||error[index+1]==L'\n';
        return false;
    };
    static const struct{const wchar_t* from;const wchar_t* to;} replacements[]={{L"Calendar",L"Mail"},{L"calendar",L"mail"}};
    for(const auto& item:replacements){
        std::size_t at=0;
        while((at=error.find(item.from,at))!=std::wstring::npos){
            if(isWordBoundary(at,true)&&isWordBoundary(at+8,false)){error.replace(at,8,item.to);at+=4;}
            else at+=8;
        }
    }
    return error;
}
inline bool Id(const std::wstring& id){return !id.empty()&&id.size()<=256&&std::all_of(id.begin(),id.end(),[](wchar_t c){return(c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'-'||c==L'_';});}
inline std::wstring TruncateSafe(std::wstring text,std::size_t maximum){
    if(text.size()>maximum){
        std::size_t limit=maximum;
        if(limit>0&&static_cast<std::uint32_t>(text[limit-1])>=0xD800&&static_cast<std::uint32_t>(text[limit-1])<=0xDBFF)--limit;
        text.resize(limit);
    }
    return text;
}
inline void AppendBounded(std::wstring& result,const std::wstring& source,std::size_t offset,std::size_t count,std::size_t maximum=2048){
    if(result.size()>=maximum||offset>=source.size())return;
    std::size_t take=(std::min)(count,(std::min)(source.size()-offset,maximum-result.size()));
    if(take>0&&offset+take<source.size()){
        const auto last=static_cast<std::uint32_t>(source[offset+take-1]);
        if(last>=0xD800&&last<=0xDBFF)--take;
    }
    result.append(source,offset,take);
}
inline std::wstring SanitizeControls(std::wstring text,std::size_t maximum=2048){
    for(auto& c:text)if(c<0x20||c==0x7f)c=L' ';
    return TruncateSafe(std::move(text),maximum);
}
inline std::wstring Clean(std::wstring text,std::size_t maximum=2048){
    return aip::datetime::Trim(SanitizeControls(std::move(text),maximum));
}
inline bool DecodeWordBytes(const std::wstring& word,std::wstring& charset,std::string& bytes){
    charset.clear();bytes.clear();
    if(word.size()>8192||word.compare(0,2,L"=?")!=0)return false;
    const auto charsetEnd=word.find(L'?',2);if(charsetEnd==std::wstring::npos||charsetEnd+3>=word.size()||word[charsetEnd+2]!=L'?'||word.substr(word.size()-2)!=L"?=")return false;
    charset=aip::datetime::Lower(word.substr(2,charsetEnd-2));
    const auto languageTag=charset.find(L'*');if(languageTag!=std::wstring::npos)charset.resize(languageTag);
    if(charset==L"utf8")charset=L"utf-8";
    const auto encoding=word[charsetEnd+1];
    const auto encoded=word.substr(charsetEnd+3,word.size()-charsetEnd-5);
    if(encoding==L'B'||encoding==L'b'){
        DWORD size=0;if(!CryptStringToBinaryW(encoded.c_str(),static_cast<DWORD>(encoded.size()),CRYPT_STRING_BASE64,nullptr,&size,nullptr,nullptr)||size>8192)return false;
        std::vector<BYTE> value(size);if(!CryptStringToBinaryW(encoded.c_str(),static_cast<DWORD>(encoded.size()),CRYPT_STRING_BASE64,value.data(),&size,nullptr,nullptr))return false;
        bytes.assign(value.begin(),value.begin()+size);
    }else if(encoding==L'Q'||encoding==L'q'){
        const auto hex=[](wchar_t c){return c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:c>=L'A'&&c<=L'F'?c-L'A'+10:-1;};
        for(std::size_t i=0;i<encoded.size();++i){auto c=encoded[i];if(c==L'_')bytes+=' ';else if(c==L'='){
            if(i+2>=encoded.size())return false;const auto a=hex(encoded[++i]),b=hex(encoded[++i]);if(a<0||b<0)return false;bytes+=static_cast<char>((a<<4)|b);
        }else if(c>0x7f)return false;else bytes+=static_cast<char>(c);}
    }else return false;
    return true;
}
inline bool DecodeCharsetBytes(const std::wstring& charset,const std::string& bytes,std::wstring& decoded){
    decoded.clear();
    if(charset==L"utf-8"){return aip::TryUtf8ToWide(bytes,decoded);}
    if(charset==L"us-ascii"||charset==L"ascii"||charset==L"iso-8859-1"||charset==L"windows-1252"){
        if(bytes.empty())return true;
        const auto page=charset==L"windows-1252"?1252u:charset==L"iso-8859-1"?28591u:20127u;
        const auto length=MultiByteToWideChar(page,0,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);if(length<=0)return false;
        decoded.resize(length);return MultiByteToWideChar(page,0,bytes.data(),static_cast<int>(bytes.size()),&decoded[0],length)!=0;
    }
    return false;
}
inline std::wstring DecodeWord(const std::wstring& word){
    std::wstring charset,decoded;std::string bytes;
    if(!DecodeWordBytes(word,charset,bytes)||!DecodeCharsetBytes(charset,bytes,decoded))return word;
    return SanitizeControls(std::move(decoded));
}
inline std::size_t EncodedWordEnd(const std::wstring& text,std::size_t begin){
    if(begin+8>text.size()||text.compare(begin,2,L"=?")!=0)return std::wstring::npos;
    const auto charsetEnd=text.find(L'?',begin+2);
    if(charsetEnd==std::wstring::npos||charsetEnd==begin+2||charsetEnd+3>=text.size()||text[charsetEnd+2]!=L'?')return std::wstring::npos;
    const auto encoding=text[charsetEnd+1];
    if(encoding!=L'B'&&encoding!=L'b'&&encoding!=L'Q'&&encoding!=L'q')return std::wstring::npos;
    const auto end=text.find(L"?=",charsetEnd+3);
    if(end==std::wstring::npos||end+2-begin>8192)return std::wstring::npos;
    for(std::size_t i=begin+2;i<end;++i){
        const auto c=text[i];
        if(c==L' '||c==L'\t'||c==L'\r'||c==L'\n')return std::wstring::npos;
        if(c==L'='&&i+1<end&&text[i+1]==L'?')return std::wstring::npos;
    }
    return end+2;
}
inline std::wstring Header(std::wstring text){
    std::wstring result;std::size_t at=0;
    while(at<text.size()&&result.size()<2048){const auto begin=text.find(L"=?",at);
        if(begin==std::wstring::npos){AppendBounded(result,text,at,text.size()-at,2048);break;}
        AppendBounded(result,text,at,begin-at,2048);
        if(result.size()>=2048)break;
        const auto wordEnd=EncodedWordEnd(text,begin);
        if(wordEnd==std::wstring::npos){AppendBounded(result,text,begin,2,2048);at=begin+2;continue;}
        std::wstring charset;std::string combined;
        std::vector<std::wstring> rawWords;
        const auto firstWord=text.substr(begin,wordEnd-begin);
        if(DecodeWordBytes(firstWord,charset,combined)){
            rawWords.push_back(firstWord);
            at=wordEnd;
            for(;;){
                auto next=at;
                while(next<text.size()&&(text[next]==L' '||text[next]==L'\t'||text[next]==L'\r'||text[next]==L'\n'))++next;
                const auto nextEnd=EncodedWordEnd(text,next);
                if(nextEnd==std::wstring::npos)break;
                std::wstring nextCharset;std::string nextBytes;
                const auto nextWord=text.substr(next,nextEnd-next);
                if(!DecodeWordBytes(nextWord,nextCharset,nextBytes)||nextCharset!=charset||combined.size()+nextBytes.size()>16384)break;
                combined+=nextBytes;rawWords.push_back(nextWord);at=nextEnd;
            }
            std::wstring decoded;
            if(DecodeCharsetBytes(charset,combined,decoded)){
                decoded=SanitizeControls(std::move(decoded));
                AppendBounded(result,decoded,0,decoded.size(),2048);
            }else{
                for(const auto& rw:rawWords){
                    const auto piece=DecodeWord(rw);
                    AppendBounded(result,piece,0,piece.size(),2048);
                }
            }
        }else{
            AppendBounded(result,firstWord,0,firstWord.size(),2048);at=wordEnd;
        }
        auto next=at;while(next<text.size()&&(text[next]==L' '||text[next]==L'\t'||text[next]==L'\r'||text[next]==L'\n'))++next;
        if(EncodedWordEnd(text,next)!=std::wstring::npos)at=next;
    }
    return Clean(std::move(result));
}
inline std::wstring Sender(std::wstring text){
    text=Header(std::move(text));const auto address=text.rfind(L'<');
    if(address!=std::wstring::npos&&address>0){auto name=aip::datetime::Trim(text.substr(0,address));
        if(name.size()>1&&name.front()==L'\"'&&name.back()==L'\"')name=name.substr(1,name.size()-2);if(!name.empty())return name;}
    if(text.size()>2&&text.front()==L'<'&&text.back()==L'>'){
        auto bare=aip::datetime::Trim(text.substr(1,text.size()-2));
        if(!bare.empty())return bare;
    }
    return text;
}
inline std::wstring DecodeHtmlEntities(const std::wstring& text){
    std::wstring out;out.reserve(text.size());
    for(std::size_t i=0;i<text.size();++i){
        if(text[i]==L'&'){
            const auto semi=text.find(L';',i+1);
            if(semi!=std::wstring::npos&&semi-i<=12){
                const auto entity=text.substr(i+1,semi-i-1);
                if(!entity.empty()&&entity[0]==L'#'){
                    std::uint32_t cp=0;bool valid=false;
                    if(entity.size()>2&&(entity[1]==L'x'||entity[1]==L'X')){
                        valid=true;
                        for(std::size_t k=2;k<entity.size();++k){
                            const wchar_t c=entity[k];
                            int d=c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:c>=L'A'&&c<=L'F'?c-L'A'+10:-1;
                            if(d<0||cp>0x10FFFF){valid=false;break;}
                            cp=(cp<<4)|static_cast<std::uint32_t>(d);
                        }
                    }else if(entity.size()>1){
                        valid=true;
                        for(std::size_t k=1;k<entity.size();++k){
                            const wchar_t c=entity[k];
                            if(c<L'0'||c>L'9'||cp>0x10FFFF){valid=false;break;}
                            cp=cp*10+static_cast<std::uint32_t>(c-L'0');
                        }
                    }
                    if(valid&&cp>0&&cp<=0x10FFFF&&(cp<0xD800||cp>0xDFFF)){
                        if(cp<0x20||cp==0x7F)out+=L' ';
                        else if(cp>0xFFFF){if constexpr(sizeof(wchar_t)==2){cp-=0x10000;out+=static_cast<wchar_t>(0xD800+(cp>>10));out+=static_cast<wchar_t>(0xDC00+(cp&0x3FF));}else out+=static_cast<wchar_t>(cp);}
                        else out+=static_cast<wchar_t>(cp);
                        i=semi;continue;
                    }
                }else{
                    const wchar_t* replacement=nullptr;
                    if(entity==L"quot")replacement=L"\"";
                    else if(entity==L"apos")replacement=L"'";
                    else if(entity==L"nbsp")replacement=L" ";
                    else if(entity==L"lt")replacement=L"<";
                    else if(entity==L"gt")replacement=L">";
                    else if(entity==L"amp")replacement=L"&";
                    else if(entity==L"mdash")replacement=L"\u2014";
                    else if(entity==L"ndash")replacement=L"\u2013";
                    else if(entity==L"hellip")replacement=L"\u2026";
                    else if(entity==L"lsquo")replacement=L"\u2018";
                    else if(entity==L"rsquo")replacement=L"\u2019";
                    else if(entity==L"ldquo")replacement=L"\u201C";
                    else if(entity==L"rdquo")replacement=L"\u201D";
                    else if(entity==L"bull")replacement=L"\u2022";
                    else if(entity==L"middot")replacement=L"\u00B7";
                    else if(entity==L"copy")replacement=L"\u00A9";
                    else if(entity==L"reg")replacement=L"\u00AE";
                    else if(entity==L"trade")replacement=L"\u2122";
                    if(replacement){out+=replacement;i=semi;continue;}
                }
            }
        }
        out+=text[i];
    }
    return out;
}
inline std::wstring Snippet(std::wstring text){
    return Clean(DecodeHtmlEntities(text),4096);
}
inline bool Count(const google::Object& object,const char* key,int& value){const auto field=object.find(key);value=0;return field==object.end()||(aip::notes::detail::ParseAsciiInt(field->second,value)&&value>=0);}
inline bool MessageRow(const std::string& json,const std::wstring& expected,const Configuration& cfg,Message& output){
    google::Object row,payload;Message message;std::wstring date;
    if(!google::ReadObject(json,row)||!google::String(row,"id",message.id,256)||message.id!=expected||
        !google::String(row,"internalDate",date,32,true))return false;
    if(!date.empty()){
        std::uint64_t number=0;for(const auto c:date){if(c<L'0'||c>L'9'||number>25340230079999ULL)return false;number=number*10+static_cast<unsigned>(c-L'0');}
        if(number>253402300799999ULL)return false;message.receivedUtc=static_cast<aip::datetime::UTC>(number/1000);
    }
    const auto body=row.find("payload");if(body!=row.end()){
        if(!google::ReadObject(body->second,payload))return false;const auto headers=payload.find("headers");
        if(headers!=payload.end()){
            std::vector<std::string> values;if(!google::Array(headers->second,values,2048))return false;bool sender=false,subject=false;
            for(const auto& raw:values){google::Object header;std::wstring name,value;
                if(!google::ReadObject(raw,header))return false;
                if(!google::String(header,"name",name,128))continue;
                name=aip::datetime::Lower(name);
                if(name==L"from"){if(!sender&&google::String(header,"value",value,65536)){sender=true;message.sender=Sender(std::move(value));}}
                else if(name==L"subject"){if(!subject&&google::String(header,"value",value,65536)){subject=true;message.subject=Header(std::move(value));}}
                if(sender&&subject)break;
            }
        }
    }
    if(cfg.preview==L"Snippet"){
        std::wstring snippet;if(!google::String(row,"snippet",snippet,8192,true))return false;message.snippet=Snippet(std::move(snippet));
    }
    output=std::move(message);return true;
}
}
inline bool FetchInbox(const Configuration& configuration,Snapshot& output,std::wstring& error,const Cancel& cancel={},const Hooks& hooks={},Session* session=nullptr){
    output={};error.clear();Configuration cfg=configuration;cfg.account=AccountConfiguration(cfg);
    unsigned lastStatus=0;
    const auto fail=[&]{if(session&&(lastStatus==401||lastStatus==403))session->Clear();if(error.empty())error=L"Gmail refresh was canceled or timed out.";error=detail::MailError(error);output={};output.error=error;return false;};
    if(cfg.maxMessages<1||cfg.maxMessages>5||(cfg.preview!=L"Headers"&&cfg.preview!=L"Snippet")){error=L"Mail preview settings are invalid.";return fail();}
    const auto bounded=aip::google_calendar::detail::Deadline(cancel,45000,hooks.inert?hooks.monotonicNow:std::function<ULONGLONG()>{});
    aip::google_calendar::detail::Sensitive access;bool fromCache=false,retried401=false;
    if(!aip::google_calendar::detail::Access(cfg.account,hooks,bounded,access,error,session,&fromCache))return fail();
    std::size_t remaining=static_cast<std::size_t>(cfg.account.maximumBytes);
    const auto request=[&](const std::wstring& url,std::string& json){
        if(!remaining){error=L"Gmail inbox data exceeded this tile's aggregate response limit.";return false;}
        auto options=cfg.account;options.maximumBytes=static_cast<int>(remaining);
        unsigned status=0;
        if(!aip::google_calendar::detail::Request(options,hooks,bounded,url,access.value,json,error,{},false,&status)){
            lastStatus=status;
            if(status==401&&fromCache&&!retried401&&session){
                retried401=true;fromCache=false;session->Clear();error.clear();lastStatus=0;
                if(!aip::google_calendar::detail::Access(cfg.account,hooks,bounded,access,error,session))return false;
                if(!aip::google_calendar::detail::Request(options,hooks,bounded,url,access.value,json,error,{},false,&lastStatus))return false;
            }else return false;
        }
        if(json.size()>remaining){error=L"Gmail inbox data exceeded the aggregate response limit.";return false;}remaining-=json.size();return true;
    };
    std::string json;detail::google::Object profile;
    if(!request(L"https://gmail.googleapis.com/gmail/v1/users/me/profile?fields=emailAddress",json)||
        !detail::google::ReadObject(json,profile)||!detail::google::String(profile,"emailAddress",output.mailboxAddress,512)||
        output.mailboxAddress.find(L'@')==std::wstring::npos||output.mailboxAddress.find_first_of(L" \t\r\n<>")!=std::wstring::npos){
        if(error.empty())error=L"Google returned an invalid Gmail account identity.";return fail();}
    detail::google::Object label;std::wstring id;
    if(!request(L"https://gmail.googleapis.com/gmail/v1/users/me/labels/INBOX?fields=id,messagesUnread,threadsUnread",json)||
        !detail::google::ReadObject(json,label)||!detail::google::String(label,"id",id,64)||id!=L"INBOX"||
        !detail::Count(label,"messagesUnread",output.unreadMessages)||!detail::Count(label,"threadsUnread",output.unreadThreads)){
        if(error.empty())error=L"Google returned an invalid Gmail unread count.";return fail();}
    auto list=L"https://gmail.googleapis.com/gmail/v1/users/me/messages?labelIds=INBOX&maxResults="+std::to_wstring(cfg.maxMessages)+L"&fields=messages(id),nextPageToken";
    if(cfg.unreadOnly)list+=L"&labelIds=UNREAD";
    detail::google::Object page;if(!request(list,json)||!detail::google::ReadObject(json,page)){if(error.empty())error=L"Google returned an invalid Gmail inbox list.";return fail();}
    std::vector<std::string> ids;const auto messages=page.find("messages");
    if(messages!=page.end()&&!detail::google::Array(messages->second,ids,static_cast<std::size_t>(cfg.maxMessages))){error=L"Gmail inbox list exceeded the requested message limit.";return fail();}
    std::set<std::wstring> unique;
    for(const auto& raw:ids){detail::google::Object item;std::wstring messageId;
        if(!detail::google::ReadObject(raw,item)||!detail::google::String(item,"id",messageId,256)||!detail::Id(messageId)||!unique.insert(messageId).second){error=L"Google returned an invalid Gmail message identity.";return fail();}
        const auto fields=cfg.preview==L"Snippet"?L"id,internalDate,snippet,payload(headers)":L"id,internalDate,payload(headers)";
        auto url=L"https://gmail.googleapis.com/gmail/v1/users/me/messages/"+messageId+L"?format=metadata&fields="+
            aip::google_calendar::detail::Query(fields)+L"&metadataHeaders=From&metadataHeaders=Subject";
        Message message;if(!request(url,json)||!detail::MessageRow(json,messageId,cfg,message)){if(error.empty())error=L"Google returned invalid Gmail message metadata.";return fail();}
        output.messages.push_back(std::move(message));
    }
    if(bounded())return fail();std::stable_sort(output.messages.begin(),output.messages.end(),[](const Message& a,const Message& b){return a.receivedUtc>b.receivedUtc;});
    output.ok=true;return true;
}
inline bool FetchMailboxAddress(const Configuration& cfg,std::wstring& address,std::wstring& error,const Cancel& cancel={},const Hooks& hooks={},Session* session=nullptr){
    address.clear();const auto account=AccountConfiguration(cfg);const auto bounded=aip::google_calendar::detail::Deadline(cancel,45000,hooks.inert?hooks.monotonicNow:std::function<ULONGLONG()>{});
    aip::google_calendar::detail::Sensitive access;bool fromCache=false;std::string json;detail::google::Object profile;
    const auto profileUrl=L"https://gmail.googleapis.com/gmail/v1/users/me/profile?fields=emailAddress";
    unsigned status=0;
    bool fetched=aip::google_calendar::detail::Access(account,hooks,bounded,access,error,session,&fromCache)&&
        aip::google_calendar::detail::Request(account,hooks,bounded,profileUrl,access.value,json,error,{},false,&status);
    if(!fetched&&status==401&&fromCache&&session){
        session->Clear();error.clear();status=0;
        fetched=aip::google_calendar::detail::Access(account,hooks,bounded,access,error,session)&&
            aip::google_calendar::detail::Request(account,hooks,bounded,profileUrl,access.value,json,error,{},false,&status);
    }
    if(!fetched||
        !detail::google::ReadObject(json,profile)||!detail::google::String(profile,"emailAddress",address,512)||address.find(L'@')==std::wstring::npos||
        address.find_first_of(L" \t\r\n<>")!=std::wstring::npos||bounded()){
        address.clear();if(session&&(status==401||status==403))session->Clear();error=error.empty()?L"Gmail account identity could not be read.":detail::MailError(error);return false;}
    return true;
}
inline std::wstring InboxUrl(const std::wstring& address){
    return address.empty()||address.size()>512||address.find(L'@')==std::wstring::npos||address.find_first_of(L" \t\r\n<>")!=std::wstring::npos?
        L"https://mail.google.com/":L"https://mail.google.com/mail/?authuser="+aip::google_calendar::detail::Query(address)+L"#inbox";
}
} }
