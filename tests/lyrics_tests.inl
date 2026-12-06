test([]{
 auto lines=parseLrc(L"[00:01][00:11]<00:01.20>One <00:02>two<00:03>\n[offset:-100]");
 CHECK(lines.size()==2&&lines[0].text==L"One two");
 CHECK(lines[0].words.size()==2&&lines[1].words.size()==2);
 CHECK(lines[0].words[1].begin==4&&lines[0].words[1].length==3);
 CHECK(std::abs(lines[1].words[0].sec-11.1)<.0001);
 CHECK(std::abs(lines[0].words[1].end-2.9)<.0001);
 CHECK(parseLrc(L"[00:02]line only")[0].words.empty());
 CHECK(parseLrc(L"[00:02]<00:04>a<00:03>b")[0].words.empty());
 CHECK(parseLrc(L"[00:02]x <not a timestamp>")[0].text==L"x <not a timestamp>");
 CHECK(parseLrc(L"[00:02]")[0].text.empty());
 CHECK(panelFavorites({2,1})[0]==1);
});
