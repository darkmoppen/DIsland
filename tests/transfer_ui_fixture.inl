 // Copied into the isolated QA app only. Drive real hit testing and mouse
 // messages but replace OLE's external drop target with a deterministic result.
 bool qaCopySucceeds=false;
 // Commands operate on one Shelf section at a time so the two sections' filters
 // and selections can be checked independently.
 bool qaClipboard=false;
 std::optional<di::ClipItem> qaCopied;
 bool qaCopy(HWND,const di::ClipItem& item){qaCopied=item;return true;}
#ifdef DI_OPENING_UI_FIXTURE
 int qaOpeningState=0;
 bool qaWatchHost=false;
 RECT qaIdleHost{};
 void qaCheckHost(){
  RECT current{};GetWindowRect(hwnd,&current);
  if(!EqualRect(&qaIdleHost,&current)||cv->w!=current.right-current.left||cv->h!=current.bottom-current.top)
   qaOpeningState|=4;
 }
#endif
#ifdef DI_SETTINGS_UI_FIXTURE
 int qaPlayPauseCount=0;
 LRESULT qaLabelOrHit(const D2D1_RECT_F& r){
  return MAKELPARAM(static_cast<int>(originX()+(r.left+r.right)*scale()/2),
                   static_cast<int>(originY()+(r.top+r.bottom)*scale()/2));
 }
 LRESULT qaSettingsLabel(LPARAM arg){
  const bool separate=settingsWindow&&IsWindowVisible(settingsWindow)&&settingsCanvas;
  if(!separate&&(!sceneReady||morphElapsed<1||!expanded||quickOpen))return 0;
  constexpr const wchar_t* labels[]={L"Light",L"Clear",L"Layout",L"Centered floating panels",L"Shortcuts",
   L"Appearance",L"Profile",L"Capture",L"Recorder setup",L"FFmpeg executable",L"Recording folder",L"COMPACT ISLAND",
   L"Music Player",L"Wallpaper",L"Edit your profile",L"Custom frame rate",L"Tinted",L"Dark",L"Glass",
   L"Updates",L"Check for updates",L"Update deferred. Check again any time.",L"Edit profile",L"System default",L"Neumorphism",L"Neobrutalism",L"Bento grid",L"Wallpaper default",L"Default"};
  if(arg<0||arg%100>=static_cast<LPARAM>(std::size(labels)))return 0;
  LRESULT count=0;
  for(const auto& [name,r]:(separate?settingsCanvas.get():cv.get())->qaLabels)if(name==labels[arg%100]){
   if(arg>=100){++count;continue;}
   if(separate){const float dpi=GetDpiForWindow(settingsWindow)/96.f;
    return MAKELPARAM(static_cast<int>((r.left+r.right)*dpi/2),static_cast<int>((r.top+r.bottom)*dpi/2));}
   return qaLabelOrHit(r);
  }
  return count;
 }
#endif
 unsigned qaLastDrop=0;
 HRESULT qaDrop(const di::ClipItem& item,DWORD* effect){
  qaLastDrop=static_cast<unsigned>(item.files.size())|
    (IsWindowVisible(hwnd)?0u:0x10000u);
  *effect=qaCopySucceeds?DROPEFFECT_COPY:DROPEFFECT_NONE;
  return qaCopySucceeds?DRAGDROP_S_DROP:DRAGDROP_S_CANCEL;
 }
 LRESULT qaTransfer(WPARAM command,LPARAM arg){
  auto rowVisible=[&](const FileRowHit& row){
   return row.clipboard==qaClipboard&&row.revision==filePanel(row.clipboard).revision&&
     fileSections[row.clipboard].revision==row.revision&&
     row.body.top>=fileViewport.top-.5f&&row.body.bottom<=fileViewport.bottom+.5f;
  };
  switch(command){
   case 1:{
    std::vector<std::wstring> paths{cfg.get(L"qaFileA"),cfg.get(L"qaFileB"),cfg.get(L"qaFileC")};
    auto bytes=transfer::fileBytes(paths);
    auto mem=transfer::storage(bytes);if(!mem)return 0;
    animations=false;qaClipboard=false;qaCopied.reset();
    dropFiles(reinterpret_cast<HDROP>(mem));
    if(shelfFiles.selection.size()!=paths.size())return 0; // incoming batch is automatically selected
    shelfFiles.selection.clear(); // start legacy selection checks with an empty selection
    clipHistory.setEnabled(true);clipHistory.setRichEnabled(true);
    clipHistory.remember(di::ClipItem::fromFiles(paths));refreshClipboardFiles();
    return 1;
   }
   case 2:case 3:case 12:{
    if(!expanded||page!=12||!sceneReady||morphElapsed<1||arg<0)return 0;
    for(const auto& row:fileRows)
     if(row.index==static_cast<size_t>(arg)&&rowVisible(row)){
      const auto r=command==2?row.check:row.body;
      const auto x=command==2?(r.left+r.right)/2:r.left+std::min((r.right-r.left)*.75f,command==12?35.f:64.f);
      return MAKELPARAM(static_cast<int>(originX()+x*scale()),
                        static_cast<int>(originY()+(r.top+r.bottom)*scale()/2));
     }
    return 0;
   }
   case 4:return static_cast<LRESULT>(filePanel(qaClipboard).selection.size());
   case 5:return qaLastDrop;
   case 6:qaCopySucceeds=(arg!=0);return 1;
   case 7:return expanded?static_cast<LRESULT>(page):0;
   case 8:qaClipboard=true;navigate(11);return 1;
   case 9:removeSelectedFiles(qaClipboard);dirty=true;return 1;
   case 10:return static_cast<LRESULT>(filePanel(qaClipboard).paths.size());
   case 11:{
    if(!expanded||page!=12||!sceneReady||morphElapsed<1||arg<0)return 0;
    for(const auto& row:fileRows)
     if(row.index==static_cast<size_t>(arg)&&rowVisible(row)){
      for(size_t i=0;i<hits.size();++i){
       const auto& h=hits[i];
       if(h.clipboard==row.clipboard&&h.r.left==row.check.left&&h.r.right==row.check.right&&
          h.r.top==row.check.top&&h.r.bottom==row.check.bottom){
        focusIndex=static_cast<int>(i);dirty=true;return 1;
       }
      }
     }
    return 0;
   }
   case 80:qaClipboard=(arg!=0);qaCopied.reset();dirty=true;return 1;
   case 81:{
    if(!expanded||page!=12||!sceneReady||morphElapsed<1)return 0;
    const auto& r=transferCopyButton[qaClipboard];
    if(r.right<=r.left||r.bottom<=r.top)return 0;
    if(r.top<fileViewport.bottom-.5f||r.bottom>targetH/scale())return 0;
    return MAKELPARAM(static_cast<int>(originX()+(r.left+r.right)*scale()/2),
                      static_cast<int>(originY()+(r.top+r.bottom)*scale()/2));
   }
   case 82:
    return qaCopied&&qaCopied->kind==di::ClipKind::Files?
     static_cast<LRESULT>(qaCopied->files.size()):0;
   case 83:{
    if(!expanded||page!=12)return 0;
    const int limit=qaClipboard?3:5;
    if(arg<-1||arg>limit)return 0;
    auto& view=filePanel(qaClipboard);
    if(view.filter!=arg){view.filter=static_cast<int>(arg);fileFilterChanged(qaClipboard);}
    return 1;
   }
   case 84:{
    if(!expanded||page!=12)return 0;
    for(const auto& row:fileRows){
     const auto& area=fileSections[row.clipboard];
     if(row.revision!=area.revision||row.revision!=filePanel(row.clipboard).revision)return 0;
     if(row.body.top<area.listTop-.5f||row.body.bottom>area.bottom+.5f||
        row.check.left<row.body.left||row.check.bottom>row.body.bottom)return 0;
    }
    for(const auto& hit:hits)if(hit.transfer&&validFocusRect(hit.r)&&
       (hit.r.top<fileViewport.top-.5f||hit.r.bottom>fileViewport.bottom+.5f))return 0;
    return 1;
   }
   case 85:{
    if(!expanded||page!=12||!sceneReady||morphElapsed<1)return 0;
    float right=0,bottom=0;
    for(const auto& row:fileRows)if(rowVisible(row)){right=std::max(right,row.body.right);bottom=std::max(bottom,row.body.bottom);}
    if(right<=0||bottom<=0)return 0;
    return MAKELPARAM(static_cast<int>(originX()+(right-1)*scale()),static_cast<int>(originY()+(bottom-1)*scale()));
   }
#ifdef DI_POLISH_UI_FIXTURE
   case 14:setFileSearch(qaClipboard,arg?L"":L"select-b.txt");return 1;
   case 15:{
    const bool section=arg?!qaClipboard:qaClipboard;
    LRESULT count=0;for(const auto& row:fileRows)if(row.clipboard==section)++count;
    return count;
   }
   case 16:undoRemovedFiles(qaClipboard);return 1;
   case 17:return quickOpen?1:0;
   case 18:hidden=true;return 1;
   case 19:
    clipHistory.remember(di::ClipItem::fromText(L"QA clipboard text"));
    ++clipEpoch;dirty=true;return 1;
   case 20:
    for(const auto& hit:hits)if(hit.transfer){
     auto item=hit.transfer();
     if(item&&item->kind==di::ClipKind::Text){
      auto payload=hit.transfer;
      setFileSearch(true,L"definitely no match");
      return payload()?2:1;
     }
    }
    return 0;
   case 21:
    snippetEditing=true;snippetDraft={L"QA snippet",L"Coffee \u2615 and \\slashes"};
    saveSnippetDraft();return static_cast<LRESULT>(snippets.size());
   case 22:
    snippetEditing=true;snippetDraft={L"Second",L"Value\twith tab"};
    saveSnippetDraft();return static_cast<LRESULT>(snippets.size());
   case 23:return static_cast<LRESULT>(snippets.size());
   case 24:
    if(arg<0)return -1;
    removeSnippet(static_cast<size_t>(arg));
    return static_cast<LRESULT>(snippets.size());
   case 25:undoSnippet();return static_cast<LRESULT>(snippets.size());
   case 26:{
    LRESULT mask=0;
    if(!snippets.empty()&&snippets[0].name==L"QA snippet"&&snippets[0].text==L"Coffee \u2615 and \\slashes")mask|=1;
    if(snippets.size()>1&&snippets[1].name==L"Second"&&snippets[1].text==L"Value\twith tab")mask|=2;
    if(snippetUndoAvailable)mask|=4;
    return mask;
   }
   case 27:{
    auto previous=quickQuery;quickQuery=L"QA snippet";LRESULT found=0;
    for(auto& item:matchingActions()){
     if(item.title==L"Copy snippet: QA snippet")++found;
     if(item.title.find(L"Coffee")!=std::wstring::npos||item.title.find(L"slashes")!=std::wstring::npos)found=-100;
    }
    quickQuery=previous;return found;
   }
#endif
#ifdef DI_CUSTOMIZE_UI_FIXTURE
   case 29:applyWidgetPreset(0,static_cast<int>(arg));return 1;
   case 30:{
    MONITORINFO mi{sizeof mi};
    if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi))return 0;
    showSnapGuides(mi.rcWork,{(mi.rcWork.left+mi.rcWork.right)/2},{(mi.rcWork.top+mi.rcWork.bottom)/2});
    return snapGuides&&IsWindowVisible(snapGuides)?1:0;
   }
   case 31:return snapGuides&&IsWindowVisible(snapGuides)?1:0;
   case 32:hideSnapGuides();return 1;
    case 33:{
    auto it=std::find_if(widgets.begin(),widgets.end(),[](const auto& w){return w->kind==0;});
    if(it==widgets.end())return 0;
    RECT proposed{};GetWindowRect(it->get()->h,&proposed);
    MONITORINFO mi{sizeof mi};
    if(!GetMonitorInfoW(MonitorFromWindow(it->get()->h,MONITOR_DEFAULTTONEAREST),&mi))return 0;
    const int width=proposed.right-proposed.left,height=proposed.bottom-proposed.top;
    proposed.left=mi.rcWork.right-width-3;proposed.top=mi.rcWork.top+40;
    proposed.right=proposed.left+width;proposed.bottom=proposed.top+height;
    SendMessageW(it->get()->h,WM_MOVING,0,reinterpret_cast<LPARAM>(&proposed));
    const bool edge=proposed.left==mi.rcWork.right-width;
    const bool guide=snapGuides&&IsWindowVisible(snapGuides)&&
     std::find(snapVertical.begin(),snapVertical.end(),mi.rcWork.right)!=snapVertical.end();
     return edge&&guide?1:2;
    }
    case 34:
     if(arg==-1){animations=false;return 1;}
     if(arg==-2){animations=true;return 1;}
     if(arg==-3){navLabels=false;dirty=true;return 1;}
     navigate(static_cast<int>(arg));return 1;
    case 35:{
     if(!expanded||!sceneReady||morphElapsed<1)return 0;
     RECT host{};GetWindowRect(hwnd,&host);
     const int x=host.left+originX(),y=host.top+originY();
     const int cx=(monitor.left+monitor.right)/2,cy=(monitor.top+monitor.bottom)/2;
     const bool centered=std::abs(x+targetW/2-cx)<=1&&std::abs(y+targetH/2-cy)<=1;
     const bool routable=hitTest({cx,y+2})==HTCLIENT&&hitTest({cx,y-1})==HTTRANSPARENT&&
                         hitTest({cx,y+targetH})==HTTRANSPARENT;
     return centered&&routable?1:2;
    }
    case 36:{
     if(!expanded||quickOpen||!sceneReady||morphElapsed<1||arg<0||
        static_cast<size_t>(arg)>=std::min(navHitCount,hits.size()))return 0;
     const auto r=hits[static_cast<size_t>(arg)].r;
     return MAKELPARAM(static_cast<int>(originX()+(r.left+r.right)*scale()/2),
                       static_cast<int>(originY()+(r.top+r.bottom)*scale()/2));
    }
    case 37:{
     if(!expanded||quickOpen||!sceneReady||morphElapsed<1)return 0;
     return MAKELPARAM(static_cast<int>(originX()+targetW/2),
                       originY()+targetH-static_cast<int>(20.f*scale()));
    }
    case 38:{
     if(!sceneReady||page!=13||animations||navHitCount!=6)return 0;
     const auto r=hits[5].r;
     const auto click=MAKELPARAM(static_cast<int>(originX()+(r.left+r.right)*scale()/2),
                                 static_cast<int>(originY()+(r.top+r.bottom)*scale()/2));
     navigate(11);
     SendMessageW(hwnd,WM_LBUTTONUP,0,click);
     return page;
    }
    case 39:{
     if(!sceneReady||morphElapsed<1)return -1;
     POINT pt{originX()+targetW/2,originY()+targetH+4};
     ClientToScreen(hwnd,&pt);
     wheel(-WHEEL_DELTA,pt);return page;
    }
    case 40:case 41:{
     if(!sceneReady||morphElapsed<1||page!=(command==40?12:3))return 0;
     const auto height=targetH;
     const auto priorFolder=folder;
     const auto priorScroll=scroll,priorWanted=wantedScroll;
     if(command==41){folder=L"QA video";lib[folder]={L"qa-missing-video.mp4"};}
     targetH=static_cast<int>(std::lround((command==40?228.f:250.f)*scale()));
     scroll=wantedScroll=0;renderScene();
     const bool reachable=command==40?std::any_of(cv->qaLabels.begin(),cv->qaLabels.end(),[&](const auto& label){return label.first.starts_with(L"Search Shelf")&&label.second.top>=0&&label.second.bottom<=fileViewport.top;}):
      hits.back().r.bottom-hits.back().r.top>=27.f||maxScroll>0;
     if(command==41){lib.erase(folder);indices.erase(folder);folder=priorFolder;}
     targetH=height;scroll=priorScroll;wantedScroll=priorWanted;renderScene();dirty=true;
     return reachable?1:2;
    }
#endif
#ifdef DI_SETTINGS_UI_FIXTURE
    case 42:return qaSettingsLabel(arg);
    case 86:return settingsWindow&&IsWindowVisible(settingsWindow)?reinterpret_cast<LRESULT>(settingsWindow):0;
    case 43:{
     if(!sceneReady||morphElapsed<1||!expanded)return 0;
     RECT r{};GetWindowRect(hwnd,&r);
     const int top=r.top+originY();
     if(std::abs(2*(top-monitor.top)+targetH-(monitor.bottom-monitor.top))<=2)return 1;
     if(std::abs(top-monitor.top-targetGap)<=1)return 2;
     if(std::abs(top+targetH-monitor.bottom+targetGap)<=1)return 3;
     return 4;
    }
    case 44:cfg.put(L"bottom",static_cast<int>(arg));geometry();dirty=true;return 1;
    case 45:return qaPlayPauseCount;
    case 46:return focusIndex>=0&&static_cast<size_t>(focusIndex)<hits.size()&&validFocusRect(hits[focusIndex].r)?1:0;
    case 47:return material;
    case 93:return int(colorMode)+1;
    case 48:{
     if(!expanded||quickOpen||!sceneReady||morphElapsed<1)return -1;
     return std::count_if(cv->qaLabels.begin(),cv->qaLabels.end(),[](const auto& label){return label.first==L"Settings";});
    }
    case 87:{
     if(page!=0||!expanded||quickOpen||!sceneReady||morphElapsed<1)return 0;
     for(const auto& hit:hits)if(hit.hint==L"Open Settings")return qaLabelOrHit(hit.r);
     return 0;
    }
    case 49:{
     if(arg==2){for(const auto& [label,r]:cv->qaLabels)if(label==L"Edit profile")return qaLabelOrHit(r);return 0;}
     const size_t slot=navHitCount+(arg?1:0);
     return page==0&&expanded&&!quickOpen&&sceneReady&&morphElapsed>=1&&hits.size()>slot?
      qaLabelOrHit(hits[slot].r):0;
    }
    case 50:return commitEdit?1:0;
    case 51:{
     for(size_t i=0;i<=hits.size();++i){
      SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
      if(focusIndex<-1)return 1;
     }
     return 2;
    }
    case 52:
     animations=true;
     SendMessageW(hwnd,WM_KEYDOWN,VK_RIGHT,0);
     SendMessageW(hwnd,WM_KEYDOWN,VK_RIGHT,0);
     return 1;
#endif
#ifdef DI_OPENING_UI_FIXTURE
    case 92:{
     if(!navOnly||!sceneReady||morphElapsed<1||hits.size()!=std::size(di::visiblePanelOrder))return 0;
     const float w=targetW/scale(),h=targetH/scale();size_t k=0;
     for(int row=0;row<di::pickerRows(tabCount);++row){int n=di::pickerColumns(tabCount,row);float left=hits[k].r.left;
      for(int col=0;col<n;++col){auto r=hits[k++].r;if(r.left<0||r.top<0||r.right>w||r.bottom>h||r.right<=r.left||r.bottom<=r.top)return 0;}
      if(std::abs(left-(w-hits[k-1].r.right))>1.f)return 0;
     }return 1;}
    case 53:qaWatchHost=false;return qaOpeningState;
    case 54:qaOpeningState=0;qaWatchHost=true;GetWindowRect(hwnd,&qaIdleHost);animations=true;return 1;
    case 55:{auto r=viewport();return MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2);}
    case 56:{auto r=viewport();return morphElapsed>=1?r.right-r.left:0;}
    case 57:{
     if(!arg){media.qaState({});qaMusicOver=false;closeKaraoke();collapse(true);return 1;}
     MediaState m;m.title=L"QA music";m.artist=L"QA";m.playing=true;m.duration=200;m.pos=23;
     auto lines=std::make_shared<std::vector<di::Line>>();
     for(int i=0;i<18;++i)lines->push_back({i*5.,L"Fixture line "+std::to_wstring(i)});
     m.timed=lines;media.qaState(m);media.qaSeeks=0;qaMusicOver=false;collapse(true);updateActivities();dirty=true;return 1;}
    case 58:qaMusicOver=arg!=0;return 1;
    case 59:return (karaokeOpen?8:0)|(hoverPlayer?4:0)|(expanded?2:0)|(spectrumIsland?1:0);
    case 60:{if(!expanded||!sceneReady||morphElapsed<1||lyricRows.empty())return 0;
     auto& r=lyricRows[lyricRows.size()/2].first;return qaLabelOrHit(r);}
    case 61:return media.qaSeeks;
    case 62:{if(arg<0)return browseUntil>clockNow();POINT p{originX()+int((lyricArea.left+lyricArea.right)*scale()/2),originY()+int((lyricArea.top+lyricArea.bottom)*scale()/2)};ClientToScreen(hwnd,&p);wheel(-120,p);return browseUntil>clockNow();}
    case 63:{auto r=viewport();POINT p{(r.left+r.right)/2,(r.top+r.bottom)/2};ClientToScreen(hwnd,&p);wheel(120,p);return 1;}
    case 64:{bool ok=false;std::jthread probe([&]{try{winrt::init_apartment(winrt::apartment_type::multi_threaded);ok=media.qaLateArt(profile);}catch(...){} });probe.join();return ok;}
    case 66:return hoverPlayer&&!karaokeOpen&&morphElapsed>=1&&sceneReady?qaLabelOrHit(miniLyrics):0;
    case 65:return sceneReady&&observedMode>=0&&!expanded&&!navOnly&&morphElapsed>=1&&activities.idlePrimary(clockNow())==di::Lyrics;
#endif
    default:return 0;
  }
 }
