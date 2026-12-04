// Optional DLL's render-only blocks -> existing Captain Web renderer.
std::vector<Web::Block> CaptainFreightPage(const std::string& id){
    const auto back=Web::Link("Freight home","captainlogistics:home");
    if(!FreightEnabled())return {Web::Note(g_freightBridgeError.empty()?"Install the separate Captain Logistics addon.":g_freightBridgeError),Web::Link("Back to Captain","captainnav:home")};
    const bool action=id.starts_with("@cc:freight-accept:")||id=="@cc:freight-archive"||id=="@cc:freight-abort-go"||id=="@cc:freight-resume";
    if(action){
        const auto epoch=g_captainLoadEpoch.load(std::memory_order_acquire);
        if(!Ui::TakeCaptainCommand(id)||GameMenuOpen(true)||!g_steps.empty()||!FreightCurrent(epoch))return {Web::Note("Action expired. Open the contract again."),back};
        FreightABI::Op op=FreightABI::Accept;int code=0;
        if(id=="@cc:freight-resume")op=FreightABI::Resume;
        else if(id=="@cc:freight-archive")op=FreightABI::Archive;
        else if(id=="@cc:freight-abort-go")op=FreightABI::Abort;
        else {auto v=std::string_view(id).substr(std::string_view("@cc:freight-accept:").size());auto parsed=std::from_chars(v.data(),v.data()+v.size(),code);
            if(parsed.ec!=std::errc{}||parsed.ptr!=v.data()+v.size())return {Web::Note("Invalid contract."),back};}
        if(!FreightCall(op,code))return {Web::Note("Logistics request failed. Check PhoneTest.log."),back};
    }else if(!FreightCall(FreightABI::Refresh))return {Web::Note("Logistics unavailable."),back};
    FreightABI::Page page{};
    if(!g_freightPage||!g_freightPage(id.c_str(),&page)||page.version!=FreightABI::Version||page.size!=sizeof(page)||page.count>FreightABI::MaxBlocks)return {Web::Note("Freight display unavailable."),back};
    std::vector<Web::Block> result;result.reserve(page.count);
    for(std::uint32_t i=0;i<page.count;++i){const auto& b=page.blocks[i];
        switch(b.kind){
            case FreightABI::Heading:result.push_back(Web::Heading(b.text));break;
            case FreightABI::Paragraph:result.push_back(Web::Paragraph(b.text));break;
            case FreightABI::Note:result.push_back(Web::Note(b.text));break;
            case FreightABI::Pair:result.push_back(Web::Pair(b.text,b.value,b.fraction));break;
            case FreightABI::Link:result.push_back(Web::Link(b.text,b.target,b.value));break;
            case FreightABI::Graphic:{Web::Block graphic{Web::Kind::kFreight};graphic.text={b.text,{}};graphic.value={b.value,{}};graphic.series={b.fill,b.stage};result.push_back(std::move(graphic));break;}
            default:return {Web::Note("Incompatible freight display block."),back};
        }
    }
    return result;
}
