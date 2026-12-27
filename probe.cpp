#include "capture.hpp"
#include <iostream>
// Inspect only our synthetic fixture in the explicitly supplied browser process.
DWORD testPid;
HWND fixture;
BOOL CALLBACK matchFixture(HWND h, LPARAM) {
    DWORD id = 0;
    GetWindowThreadProcessId(h, &id);
    if (id != testPid)
        return TRUE;
    wchar_t title[256]{};
    GetWindowTextW(h, title, 256);
    if (W(title).starts_with(L"MintRead-QA-7dd509")) {
        fixture = h;
        return FALSE;
    }
    return TRUE;
}
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    testPid = std::stoul(argv[1]);
    Apartment a;
    ComPtr<IUIAutomation> ui;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ui))))
        return 3;
    int docs = 0, pats = 0, found = 0;
    for (int i = 0; i < 18; ++i) {
        Sleep(500);
        fixture = nullptr;
        EnumWindows(matchFixture, 0);
        if (!fixture)
            continue;
        if (!IsWindowVisible(fixture))
            SetWindowPos(fixture, HWND_BOTTOM, -14000, -14000, 840, 660, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        ComPtr<IUIAutomationElement> root;
        if (FAILED(ui->ElementFromHandle(fixture, &root)) || !root)
            continue;
        ComPtr<IUIAutomationCondition> cond;
        VARIANT type{};
        type.vt = VT_I4;
        type.lVal = UIA_DocumentControlTypeId;
        if (FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, type, &cond)))
            continue;
        ComPtr<IUIAutomationElement> doc;
        ComPtr<IUIAutomationElementArray> elements;
        if (FAILED(root->FindAll(TreeScope_Descendants, cond.Get(), &elements)) || !elements)
            continue;
        int size = 0;
        elements->get_Length(&size);
        docs = max(docs, size);
        for (int k = 0; k < size; k++) {
            doc.Reset();
            if (FAILED(elements->GetElement(k, &doc)) || !doc)
                continue;
            ComPtr<IUIAutomationTextPattern> pat;
            ComPtr<IUIAutomationTextRangeArray> ranges;
            ComPtr<IUIAutomationTextRange> r;
            if (SUCCEEDED(doc->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&pat))) && pat &&
                SUCCEEDED(pat->GetSelection(&ranges)) && ranges && SUCCEEDED(ranges->GetElement(0, &r)) &&
                r && trim(rangeText(r.Get(), 20)) == L"expression") {
                std::cout << "PASS: selected expression from browser document" << std::endl;
                return 0;
            }
            if (pat)
                pats++;
            if (r)
                found++;
        }
    }
    std::cout << "docs=" << docs << " patterns=" << pats << " ranges=" << found << " ";
    std::cout << (fixture ? "UNVERIFIED: no matching UIA range" : "UNVERIFIED: no fixture window")
              << std::endl;
    return 1;
}
