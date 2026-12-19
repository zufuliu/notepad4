// This file is part of Notepad4.
// See License.txt for details about distribution and modification.

namespace {

bool UseSystemDialogColors() noexcept {
	HIGHCONTRAST contrast{sizeof(HIGHCONTRAST)};
	return !SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
		|| (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

bool DrawToolbarCustomizationRow(HWND dialog, const DRAWITEMSTRUCT &item) noexcept {
	constexpr DWORD required = LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
	if (item.CtlType != ODT_LISTBOX || item.itemID == UINT(-1)
		|| GetParent(item.hwndItem) != dialog || (GetWindowStyle(item.hwndItem) & required) != required) {
		return false;
	}
	const HWND toolbar = GetDlgItem(GetDlgItem(hwndMain, IDC_REBAR), IDC_TOOLBAR);
	const auto images = AsPointer<HIMAGELIST>(SendMessage(toolbar, TB_GETIMAGELIST, 0, 0));
	const int height = item.rcItem.bottom - item.rcItem.top;
	int iconWidth = 0;
	int iconHeight = 0;
	if (height <= 0 || !images || !ImageList_GetIconSize(images, &iconWidth, &iconHeight) || iconHeight <= height) {
		return false;
	}
	WCHAR text[256];
	const LRESULT length = SendMessage(item.hwndItem, LB_GETTEXTLEN, item.itemID, 0);
	if (length <= 0 || length >= COUNTOF(text)
		|| SendMessage(item.hwndItem, LB_GETTEXT, item.itemID, AsInteger<LPARAM>(text)) != length) {
		return false;
	}
	int command = 0;
	int image = I_IMAGENONE;
	for (int index = 0; ; ++index) {
		WCHAR label[128];
		NMTOOLBAR button{};
		button.hdr = {toolbar, IDC_TOOLBAR, TBN_GETBUTTONINFO};
		button.iItem = index;
		button.pszText = label;
		button.cchText = COUNTOF(label);
		if (!SendMessage(hwndMain, WM_NOTIFY, IDC_TOOLBAR, AsInteger<LPARAM>(&button))) {
			break;
		}
		if (button.tbButton.idCommand && lstrcmp(text, label) == 0) {
			if (command) {
				return false;
			}
			command = button.tbButton.idCommand;
			image = button.tbButton.iBitmap;
		}
	}
	if (!command) {
		return false;
	}
	TBBUTTONINFO info{sizeof(TBBUTTONINFO)};
	info.dwMask = TBIF_IMAGE;
	if (SendMessage(toolbar, TB_GETBUTTONINFO, command, AsInteger<LPARAM>(&info)) >= 0) {
		image = info.iImage;
	}
	if (image < 0 || image >= ImageList_GetImageCount(images)) {
		return false;
	}
	iconWidth = max(1, MulDiv(iconWidth, height, iconHeight));

	HDC dc = item.hDC;
	const int saved = SaveDC(dc);
	if (!saved) {
		return false;
	}
	const RECT &row = item.rcItem;
	IntersectClipRect(dc, row.left, row.top, row.right, row.bottom);
	const bool selected = (item.itemState & ODS_SELECTED) != 0;
	const bool highlighted = selected && GetFocus() == item.hwndItem;
	const bool disabled = (item.itemState & ODS_DISABLED) != 0 || !IsWindowEnabled(item.hwndItem);
	FillRect(dc, &row, highlighted ? GetSysColorBrush(COLOR_HIGHLIGHT) : GetDarkBrush(DarkBrush_CtrlBackgroundBrush));
	const COLORREF color = highlighted ? GetSysColor(COLOR_HIGHLIGHTTEXT)
		: disabled ? DarkColor_DisabledTextColor : DarkColor_TextColor;
	SetTextColor(dc, color);
	SetBkMode(dc, TRANSPARENT);
	if (const auto font = SendMessage(item.hwndItem, WM_GETFONT, 0, 0)) {
		SelectObject(dc, AsPointer<HFONT>(font));
	}

	const DWORD exStyle = GetWindowExStyle(item.hwndItem);
	const bool physicalRight = (exStyle & (WS_EX_RIGHT | WS_EX_LAYOUTRTL)) != 0;
	const bool rightAligned = physicalRight != ((GetLayout(dc) & LAYOUT_RTL) != 0);
	const int padding = MulDiv(4, GetWindowDPI(item.hwndItem), USER_DEFAULT_SCREEN_DPI);
	RECT label{row.left + padding, row.top, row.right - padding, row.bottom};
	const UINT drawFlags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS
		| ((exStyle & WS_EX_RTLREADING) ? DT_RTLREADING : 0);
	const int iconLeft = rightAligned ? label.right - iconWidth : label.left;
	if (rightAligned) {
		label.right = iconLeft - padding;
	} else {
		label.left = iconLeft + iconWidth + padding;
	}
	const BOOL drawn = ImageList_DrawEx(images, image, dc, iconLeft, row.top,
		iconWidth, height, CLR_NONE, CLR_NONE, ILD_TRANSPARENT | ILD_SCALE);
	DrawText(dc, text, -1, &label, drawFlags | (rightAligned ? DT_RIGHT : DT_LEFT));
	if (selected && !highlighted) {
		FrameRect(dc, &row, GetSysColorBrush(COLOR_HIGHLIGHT));
	}
	if ((item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) {
		DrawFocusRect(dc, &row);
	}
	RestoreDC(dc, saved);
	return drawn != FALSE;
}

}
