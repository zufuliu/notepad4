// Scintilla source code edit control
/** @file Document.h
 ** Text document that handles notifications, DBCS, styling, words and end of line.
 **/
// Copyright 1998-2011 by Neil Hodgson <neilh@scintilla.org>
// The License.txt file describes the conditions under which this software may be distributed.
#pragma once

namespace Scintilla::Internal {

class DocWatcher;
class DocModification;
class Document;
class LineMarkers;
class LineLevels;
class LineState;
class LineAnnotation;

enum class EncodingFamily {
	eightBit, unicode, dbcs
};

/**
 * The range class represents a range of text in a document.
 * The two values are not sorted as one end may be more significant than the other
 * as is the case for the selection where the end position is the position of the caret.
 * If either position is invalidPosition then the range is invalid and most operations will fail.
 */
class Range {
public:
	Sci::Position start;
	Sci::Position end;

	explicit Range(Sci::Position pos = 0) noexcept :
		start(pos), end(pos) {}
	constexpr Range(Sci::Position start_, Sci::Position end_) noexcept :
		start(start_), end(end_) {}

	bool operator==(const Range &other) const noexcept {
		return (start == other.start) && (end == other.end);
	}

	[[nodiscard]] bool Valid() const noexcept {
		return (start >= 0) && (end >= 0);
	}

	[[nodiscard]] bool Empty() const noexcept {
		return start == end;
	}

	[[nodiscard]] Sci::Position First() const noexcept {
		return std::min(start, end);
	}

	[[nodiscard]] Sci::Position Last() const noexcept {
		return std::max(start, end);
	}

	// Is the position within the range?
	[[nodiscard]] bool Contains(Sci::Position pos) const noexcept {
		if (start < end) {
			return (pos >= start && pos <= end);
		}
		return (pos <= start && pos >= end);
	}

	// Is the character after pos within the range?
	[[nodiscard]] bool ContainsCharacter(Sci::Position pos) const noexcept {
		if (start < end) {
			return (pos >= start && pos < end);
		}
		return (pos < start && pos >= end);
	}

	[[nodiscard]] bool Contains(Range other) const noexcept {
		return Contains(other.start) && Contains(other.end);
	}

	[[nodiscard]] bool Overlaps(Range other) const noexcept {
		return
			Contains(other.start) ||
			Contains(other.end) ||
			other.Contains(start) ||
			other.Contains(end);
	}
};

/**
 * The ForwardRange class represents a range of text in a document.
 * It is ordered so that the start is always less than or equal to the end.
 */
class ForwardRange {
	Sci::Position start = 0;
	Sci::Position end = 0;
public:
	constexpr ForwardRange() noexcept = default;

	constexpr ForwardRange(Sci::Position start_, Sci::Position end_) noexcept :
		start(start_), end(end_) {
		PLATFORM_ASSERT(start_ <= end_);
	}

	explicit constexpr ForwardRange(const Range &range) noexcept :
		start(range.start), end(range.end) {
		PLATFORM_ASSERT(start <= end);
	}

	explicit constexpr operator Range() const noexcept {
		return { start, end };
	}

	bool operator==(const ForwardRange &other) const noexcept {
		return (start == other.start) && (end == other.end);
	}

	[[nodiscard]] bool Empty() const noexcept {
		return start == end;
	}

	[[nodiscard]] Sci::Position First() const noexcept {
		return start;
	}

	[[nodiscard]] Sci::Position Last() const noexcept {
		return end;
	}

	// Is the character after pos within the range?
	[[nodiscard]] bool ContainsCharacter(Sci::Position pos) const noexcept {
		return (pos >= start && pos < end);
	}
};

/**
 * Interface class for regular expression searching
 */
class RegexSearchBase {
public:
	virtual ~RegexSearchBase() = default;

	virtual Sci::Position FindText(const Document *doc, Sci::Position minPos, Sci::Position maxPos, const char *pattern, Scintilla::FindOption flags, Sci::Position *length) = 0;

	///@return String with the substitutions, must remain valid until the next call or destruction
	virtual const char *SubstituteByPosition(const Document *doc, const char *text, Sci::Position *length) = 0;
};

/// Factory function for RegexSearchBase
extern RegexSearchBase *CreateRegexSearch(const CharClassify *charClassTable);

struct StyledText {
	size_t length;
	const char *text;
	bool multipleStyles;
	size_t style;
	const unsigned char *styles;
	StyledText(size_t length_, const char *text_, bool multipleStyles_, int style_, const unsigned char *styles_) noexcept :
		length(length_), text(text_), multipleStyles(multipleStyles_), style(style_), styles(styles_) {}
	// Return number of bytes from start to before '\n' or end of text.
	// Return 1 when start is outside text
	[[nodiscard]] size_t LineLength(size_t start) const noexcept {
		size_t cur = start;
		while ((cur < length) && (text[cur] != '\n')) {
			cur++;
		}
		return cur - start;
	}
	[[nodiscard]] size_t StyleAt(size_t i) const noexcept {
		return multipleStyles ? styles[i] : style;
	}
	[[nodiscard]] std::string_view AsView() const noexcept {
		return { text, length };
	}
};

class HighlightDelimiter {
	bool isEnabled = false;
	Sci::Line beginFoldBlock = -1;	// Begin of current fold block
	Sci::Line endFoldBlock = -1;	// End of current fold block
	Sci::Line firstChangeableLineBefore = -1;	// First line that triggers repaint before starting line that determined current fold block
	Sci::Line firstChangeableLineAfter = -1;	// First line that triggers repaint after starting line that determined current fold block
public:
	HighlightDelimiter() noexcept = default;

	void SetEnabled(bool isEnabled_) noexcept {
		isEnabled = isEnabled_;
	}

	void Set(Sci::Line beginFoldBlock_, Sci::Line endFoldBlock_, Sci::Line firstChangeableLineBefore_,
		Sci::Line firstChangeableLineAfter_) noexcept {
		beginFoldBlock = beginFoldBlock_;
		endFoldBlock = endFoldBlock_;
		firstChangeableLineBefore = firstChangeableLineBefore_;
		firstChangeableLineAfter = firstChangeableLineAfter_;
 	}

	void Clear() noexcept {
		beginFoldBlock = -1;
		endFoldBlock = -1;
		firstChangeableLineBefore = -1;
		firstChangeableLineAfter = -1;
	}

	[[nodiscard]] bool IsEnabled() const noexcept {
		return isEnabled;
	}

	[[nodiscard]] bool NeedsDrawing(Sci::Line line) const noexcept {
		return isEnabled && (line <= firstChangeableLineBefore || line >= firstChangeableLineAfter);
	}

	[[nodiscard]] bool IsFoldBlockHighlighted(Sci::Line line) const noexcept {
		return isEnabled && InRangeInclusive(beginFoldBlock, line) && line <= endFoldBlock;
	}

	[[nodiscard]] bool IsHeadOfFoldBlock(Sci::Line line) const noexcept {
		return beginFoldBlock == line && line < endFoldBlock;
	}

	[[nodiscard]] bool IsBodyOfFoldBlock(Sci::Line line) const noexcept {
		return IsValidIndex(beginFoldBlock, line) && line < endFoldBlock;
	}

	[[nodiscard]] bool IsTailOfFoldBlock(Sci::Line line) const noexcept {
		return IsValidIndex(beginFoldBlock, line) && line == endFoldBlock;
	}
};

// Base class for view state that can be held and transferred without understanding the contents.
// Declared here but real implementation subclass declared in EditModel
struct ViewState {
	ViewState() noexcept = default;
	// Deleted so ViewState objects can not be copied
	ViewState(const ViewState &) = delete;
	ViewState(ViewState &&) = delete;
	ViewState &operator=(const ViewState &) = delete;
	ViewState &operator=(ViewState &&) = delete;
	virtual ~ViewState() noexcept = default;

	virtual void TruncateUndo(int index) = 0;
};

using ViewStateShared = std::shared_ptr<ViewState>;

struct LexerReleaser {
	// Called by unique_ptr to destroy/free the Resource
	void operator()(Scintilla::ILexer5 *pLexer) const noexcept {
		// ILexer5::Release must not throw, ignore if it does.
		pLexer->Release();
	}
};

using LexerInstance = std::unique_ptr<Scintilla::ILexer5, LexerReleaser>;

// LexInterface defines the interface to ILexer used in Document.
// The LexState subclass is actually created and that is used within ScintillaBase
// to provide more methods that are exposed through Scintilla's external API.
class LexInterface {
protected:
	Document *pdoc;
	LexerInstance instance;
	bool performingStyle = false;	///< Prevent reentrance
	bool enableUrlHighlight = false;
	int lexerLanguage = 0;
	uint32_t urlIgnoreStyle[8];
public:
	explicit LexInterface(Document *pdoc_) noexcept;
	LexInterface(const LexInterface &) = delete;
	LexInterface(LexInterface &&) = delete;
	LexInterface &operator=(const LexInterface &) = delete;
	LexInterface &operator=(LexInterface &&) = delete;
	virtual ~LexInterface() noexcept;
	void Colourise(Sci::Position start, Sci::Position end);
	virtual Scintilla::LineEndType LineEndTypesSupported() const noexcept;
	[[nodiscard]] bool UseContainerLexing() const noexcept;
};

struct RegexError final : public std::runtime_error {
	RegexError() : std::runtime_error("regex failure") {}
};

/**
 * The ActionDuration class stores the average time taken for some action such as styling or
 * wrapping a line. It is used to decide how many repetitions of that action can be performed
 * on idle to maximize efficiency without affecting application responsiveness.
 * The duration changes if the time for the action changes. For example, if a simple lexer is
 * changed to a complex lexer. Changes are damped and clamped to avoid short periods of easy
 * or difficult processing moving the value too far leading to inefficiency or poor user
 * experience.
 */

class ActionDuration {
	double duration;
	static constexpr double minDuration = 1e-7;
	static constexpr double maxDuration = 1e-4;
	// measure time in KiB instead of byte.
	static constexpr int unitBytes = 1024;
public:
	static constexpr int InitialBytes = 1024*1024;
	explicit ActionDuration(double initial) noexcept : duration{initial} {}
	void AddSample(Sci::Position numberActions, double durationOfActions) noexcept;
	[[nodiscard]] double Duration() const noexcept {
		return duration;
	}
	[[nodiscard]] int ActionsInAllowedTime(double secondsAllowed) const noexcept;
};

 /**
 * A whole character (code point) with a value and width in bytes.
 * For UTF-8, the value is the code point value.
 * For DBCS, its jamming the lead and trail bytes together.
 * For 8 bit encodings, is just the byte value.
 */
struct CharacterExtracted {
	unsigned int character;
	unsigned int widthBytes;

	constexpr CharacterExtracted(unsigned int character_, unsigned int widthBytes_) noexcept :
		character(character_), widthBytes(widthBytes_) {
	}

	// For UTF-8:
	CharacterExtracted(const unsigned char *charBytes, size_t widthCharBytes) noexcept;

	// For DBCS characters turn 2 bytes into an int
	static constexpr CharacterExtracted DBCS(unsigned char lead, unsigned char trail) noexcept {
		return CharacterExtracted((lead << 8) | trail, 2);
	}
};

struct CharacterWideInfo {
	unsigned int lenCharacters = 0;
	unsigned int lenBytes = 0;
	wchar_t buffer[2]{};
};

/**
 */
class Document : PerLine, public Scintilla::IDocument, public Scintilla::ILoader, public Scintilla::IDocumentEditable {

public:
	/** Used to pair watcher pointer with user data. */
	struct WatcherWithUserData {
		DocWatcher *watcher = nullptr;
		void *userData = nullptr;
		WatcherWithUserData(DocWatcher *watcher_, void *userData_)noexcept :
			watcher(watcher_), userData(userData_) {}
		bool operator==(const WatcherWithUserData &other) const noexcept {
			return (watcher == other.watcher) && (userData == other.userData);
		}
	};

private:
	int refCount = 0;
	CellBuffer cb;
	CharClassify charClass;
#if 0
	CharacterCategoryMap charMap;
#endif
	std::unique_ptr<CaseFolder> pcf;
	Sci::Position endStyled = 0;
	int styleClock = 0;
	int enteredModification = 0;
	int enteredStyling = 0;
	int enteredReadOnlyCount = 0;

	std::optional<bool> delaySavePoint;
	bool insertionSet = false;
	std::string insertion;

	std::vector<WatcherWithUserData> watchers;

	// ldSize is not real data - it is for dimensions and loops
	enum lineData {
		ldMarkers, ldLevels, ldState, ldMargin, ldAnnotation, ldEOLAnnotation, ldSize
	};
	std::unique_ptr<PerLine> perLineData[ldSize];
	LineMarkers *Markers() const noexcept;
	LineLevels *Levels() const noexcept;
	LineState *States() const noexcept;
	LineAnnotation *Margins() const noexcept;
	LineAnnotation *Annotations() const noexcept;
	LineAnnotation *EOLAnnotations() const noexcept;

	std::unique_ptr<RegexSearchBase> regex;
	std::unique_ptr<LexInterface> pli;
	std::unique_ptr<DBCSCharClassify> dbcsCharClass;

	//std::map<void *, ViewStateShared> viewData;
	ViewStateShared viewData;

public:

	Scintilla::EndOfLine eolMode = Scintilla::EndOfLine::CrLf;
	/// Can also be SC_CP_UTF8 to enable UTF-8 mode
	int dbcsCodePage = Scintilla::CpUtf8;
	Scintilla::LineEndType lineEndBitSet = Scintilla::LineEndType::Default;
	static constexpr int standardTabSize = 8;
	int tabInChars = standardTabSize;
	int indentInChars = 0;
	int actualIndentInChars = standardTabSize;
	bool useTabs = true;
	bool tabIndents = true;
	uint8_t backspaceUnindents = false;
	uint8_t unused1 = 0;
	uint8_t forwardSafeChar = 0x7f;
	uint8_t backwardSafeChar = 0x7f;
	uint8_t asciiForwardSafeChar = 0xff;
	uint8_t asciiBackwardSafeChar = 0xff;
	ActionDuration durationStyleOneUnit;

	const std::unique_ptr<IDecorationList> decorations;

	explicit Document(Scintilla::DocumentOption options);
	// Deleted so Document objects can not be copied.
	Document(const Document &) = delete;
	Document(Document &&) = delete;
	void operator=(const Document &) = delete;
	Document &operator=(Document &&) = delete;
	~Document() override;

	int SCI_METHOD AddRef() noexcept override;
	int SCI_METHOD Release() noexcept override;

	// From PerLine
	void Init() override;
	bool IsActive() const noexcept override;
	void InsertLine(Sci::Line line) override;
	void InsertLines(Sci::Line line, Sci::Line lines) override;
	void RemoveLine(Sci::Line line) override;

	Scintilla::LineEndType LineEndTypesSupported() const noexcept;
	bool SetDBCSCodePage(int dbcsCodePage_);
	Scintilla::LineEndType GetLineEndTypesAllowed() const noexcept {
		return cb.GetLineEndTypes();
	}
	bool SetLineEndTypesAllowed(Scintilla::LineEndType lineEndBitSet_);
	Scintilla::LineEndType GetLineEndTypesActive() const noexcept {
		return cb.GetLineEndTypes();
	}

	int SCI_METHOD Version() const noexcept override {
		return Scintilla::dvRelease4;
	}
	int SCI_METHOD DEVersion() const noexcept override {
		return Scintilla::deRelease0;
	}

	void SCI_METHOD SetErrorStatus(int status) noexcept override;
	void CheckPosition(Sci::Position pos) const;

	Sci_Line SCI_METHOD LineFromPosition(Sci_Position pos) const noexcept override;
	Sci::Line SciLineFromPosition(Sci::Position pos) const noexcept;	// Avoids casting LineFromPosition
	Sci::Position ClampPositionIntoDocument(Sci::Position pos) const noexcept;
	bool ContainsLineEnd(const char *s, Sci::Position length) const noexcept {
		return cb.ContainsLineEnd(s, length);
	}
	bool IsCrLf(Sci::Position pos) const noexcept;
	int LenChar(Sci::Position pos, bool *invalid = nullptr) const noexcept;
	bool InGoodUTF8(Sci::Position pos, Sci::Position &start, Sci::Position &end) const noexcept;
	Sci::Position MovePositionOutsideChar(Sci::Position pos, int moveDir, bool checkLineEnd = true) const noexcept;
	Sci::Position NextPosition(Sci::Position pos, int moveDir) const noexcept;
	bool NextCharacter(Sci::Position &pos, int moveDir) const noexcept;	// Returns true if pos changed
	CharacterExtracted CharacterAfter(Sci::Position position) const noexcept;
	CharacterExtracted CharacterBefore(Sci::Position position) const noexcept;
	Sci_Position SCI_METHOD GetRelativePosition(Sci_Position positionStart, Sci_Position characterOffset) const noexcept override;
	Sci::Position GetRelativePositionUTF16(Sci::Position positionStart, Sci::Position characterOffset) const noexcept;
	int SCI_METHOD GetCharacterAndWidth(Sci_Position position, Sci_Position *pWidth) const noexcept override;
	CharacterClass SCI_METHOD GetCharacterClass(unsigned int ch) const noexcept override;
	void SCI_METHOD GetBufferView(SplitView &cbView, SplitView &styleView) const noexcept override;
	int SCI_METHOD CodePage() const noexcept override;
	bool SCI_METHOD IsDBCSLeadByte(unsigned char ch) const noexcept override;
	bool IsDBCSLeadByteNoExcept(unsigned char ch) const noexcept {
		return dbcsCharClass->IsLeadByte(ch);
	}
	bool IsDBCSTrailByteNoExcept(unsigned char ch) const noexcept {
		return dbcsCharClass->IsTrailByte(ch);
	}
	const DBCSCharClassify *GetDBCSCharClass() const noexcept {
		return dbcsCharClass.get();
	}
	const DBCSByteMask *GetDBCSByteMask() const noexcept {
		return dbcsCharClass ? &dbcsCharClass->GetByteMask() : nullptr;
	}
	bool IsDBCSDualByteAt(Sci::Position pos) const noexcept;
	int DBCSDrawBytes(const char *text, size_t length) const noexcept;
	static size_t DiscardLastCombinedCharacter(const char *text, size_t lengthSegment, size_t lenBytes) noexcept;
	size_t SafeSegment(const char *text, size_t lengthSegment, EncodingFamily encodingFamily) const noexcept;
	EncodingFamily CodePageFamily() const noexcept;

	// Gateways to modifying document
	void ModifiedAt(Sci::Position pos) noexcept;
	void CheckReadOnly() noexcept;
	void TrimReplacement(std::string_view &text, Range &range) const noexcept;
	bool DeleteChars(Sci::Position pos, Sci::Position len);
	Sci::Position InsertString(Sci::Position position, const char *s, Sci::Position insertLength);
	Sci::Position InsertString(Sci::Position position, std::string_view sv);
	void ChangeInsertion(const char *s, Sci::Position length);
	int SCI_METHOD AddData(const char *data, Sci_Position length) override;
	IDocumentEditable *AsDocumentEditable() noexcept {
		return this;
	}
	void * SCI_METHOD ConvertToDocument() noexcept override;
	Sci::Position Undo();
	Sci::Position Redo();
	bool CanUndo() const noexcept {
		return cb.CanUndo();
	}
	bool CanRedo() const noexcept {
		return cb.CanRedo();
	}
	void DeleteUndoHistory() noexcept {
		cb.DeleteUndoHistory();
	}
	bool SetUndoCollection(bool collectUndo) noexcept {
		return cb.SetUndoCollection(collectUndo);
	}
	bool IsCollectingUndo() const noexcept {
		return cb.IsCollectingUndo();
	}
	void BeginUndoAction(bool coalesceWithPrior = false) noexcept {
		cb.BeginUndoAction(coalesceWithPrior);
	}
	void EndUndoAction() noexcept;
	bool AfterUndoSequenceStart() const noexcept {
		return cb.AfterUndoSequenceStart();
	}
	int UndoSequenceDepth() const noexcept;
	void AddUndoAction(Sci::Position token, bool mayCoalesce) {
		cb.AddUndoAction(token, mayCoalesce);
	}
	void SetSavePoint();
	bool IsSavePoint() const noexcept {
		return cb.IsSavePoint();
	}
	void BeginDelaySavePoint() noexcept;
	void EndDelaySavePoint() noexcept;

	void TentativeStart() noexcept {
		cb.TentativeStart();
	}
	void TentativeCommit() noexcept {
		cb.TentativeCommit();
	}
	void TentativeUndo();
	bool TentativeActive() const noexcept {
		return cb.TentativeActive();
	}

	int UndoActions() const noexcept;
	void SetUndoSavePoint(int action) noexcept;
	int UndoSavePoint() const noexcept;
	void SetUndoDetach(int action) noexcept;
	int UndoDetach() const noexcept;
	void SetUndoTentative(int action) noexcept;
	int UndoTentative() const noexcept;
	void SetUndoCurrent(int action);
	int UndoCurrent() const noexcept;
	int UndoActionType(int action) const noexcept;
	Sci::Position UndoActionPosition(int action) const noexcept;
	std::string_view UndoActionText(int action) const noexcept;
	void PushUndoActionType(int type, Sci::Position position);
	void ChangeLastUndoActionText(size_t length, const char *text);

	void ChangeHistorySet(bool enable) {
		cb.ChangeHistorySet(enable);
	}
	[[nodiscard]] int EditionAt(Sci::Position pos) const noexcept {
		return cb.EditionAt(pos);
	}
	[[nodiscard]] Sci::Position EditionEndRun(Sci::Position pos) const noexcept {
		return cb.EditionEndRun(pos);
	}
	[[nodiscard]] unsigned int EditionDeletesAt(Sci::Position pos) const noexcept {
		return cb.EditionDeletesAt(pos);
	}
	[[nodiscard]] Sci::Position EditionNextDelete(Sci::Position pos) const noexcept {
		return cb.EditionNextDelete(pos);
	}

	const char * SCI_METHOD BufferPointer() noexcept override {
		return cb.BufferPointer();
	}
	const char *RangePointer(Sci::Position position, Sci::Position rangeLength) noexcept {
		return cb.RangePointer(position, rangeLength);
	}
	Sci::Position GapPosition() const noexcept {
		return cb.GapPosition();
	}

	int SCI_METHOD GetLineIndentation(Sci_Line line) const noexcept override;
	Sci::Position SetLineIndentation(Sci::Line line, Sci::Position indent);
	Sci::Position GetLineIndentPosition(Sci::Line line) const noexcept;
	Sci::Position GetColumn(Sci::Position pos, Sci::Line line = -1) const noexcept;
	Sci::Position CountCharacters(Sci::Position startPos, Sci::Position endPos) const noexcept;
	void CountCharactersAndColumns(Scintilla::sptr_t lParam) const noexcept;
	Sci::Position CountUTF16(Sci::Position startPos, Sci::Position endPos) const noexcept;
	Sci::Position FindColumn(Sci::Line line, Sci::Position column, Sci::Position endPos = -1, Scintilla::ColumnType type = Scintilla::ColumnType::Default) const noexcept;
	void Indent(bool forwards, Sci::Line lineBottom, Sci::Line lineTop);
	static std::string TransformLineEnds(std::string_view s, Scintilla::EndOfLine eolModeWanted);
	void ConvertLineEnds(Scintilla::EndOfLine eolModeSet);
	std::string_view EOLString() const noexcept;
	void SetReadOnly(bool set) noexcept {
		cb.SetReadOnly(set);
	}
	bool IsReadOnly() const noexcept {
		return cb.IsReadOnly();
	}
	bool IsLarge() const noexcept {
		return cb.IsLarge();
	}
	Scintilla::DocumentOption Options() const noexcept;

	void DelChar(Sci::Position pos);
	void DelCharBack(Sci::Position pos);
	Sci::Position BackSpace(Sci::Position caretPosition, bool allowLineStartDeletion);

	char CharAt(Sci::Position position) const noexcept {
		return cb.CharAt(position);
	}
	unsigned char UCharAt(Sci::Position position) const noexcept {
		return cb.UCharAt(position);
	}
	void GetCharRange(char *buffer, Sci_Position position, Sci_Position lengthRetrieve) const noexcept {
		cb.GetCharRange(buffer, position, lengthRetrieve);
	}
	unsigned char SCI_METHOD StyleAt(Sci_Position position) const noexcept override {
		return cb.StyleAt(position);
	}
	unsigned char StyleIndexAt(Sci_Position position) const noexcept {
		return cb.StyleAt(position);
	}
	void GetStyleRange(unsigned char *buffer, Sci::Position position, Sci::Position lengthRetrieve) const noexcept {
		cb.GetStyleRange(buffer, position, lengthRetrieve);
	}
	int CheckRange(const char *chars, const char *styles, Sci::Position position, Sci::Position rangeLength) const noexcept {
		return cb.CheckRange(chars, styles, position, rangeLength);
	}
	MarkerMask GetMark(Sci::Line line, bool includeChangeHistory) const noexcept;
	Sci::Line MarkerNext(Sci::Line lineStart, MarkerMask mask) const noexcept;
	int AddMark(Sci::Line line, int markerNum);
	void AddMarkSet(Sci::Line line, MarkerMask valueSet);
	void DeleteMark(Sci::Line line, int markerNum);
	void DeleteMarkFromHandle(int markerHandle);
	void DeleteAllMarks(int markerNum);
	Sci::Line LineFromHandle(int markerHandle) const noexcept;
	int MarkerNumberFromLine(Sci::Line line, int which) const noexcept;
	int MarkerHandleFromLine(Sci::Line line, int which) const noexcept;
	Sci_Position SCI_METHOD LineStart(Sci_Line line) const noexcept override;
	bool IsLineStartPosition(Sci::Position position) const noexcept;
	Sci_Position SCI_METHOD LineEnd(Sci_Line line) const noexcept override;
	Sci::Position LineStartPosition(Sci::Position position) const noexcept;
	Sci::Position LineEndPosition(Sci::Position position) const noexcept;
	bool IsLineEndPosition(Sci::Position position) const noexcept;
	bool IsPositionInLineEnd(Sci::Position position) const noexcept;
	Sci::Position VCHomePosition(Sci::Position position) const noexcept;
	Sci::Position IndexLineStart(Sci::Line line, Scintilla::LineCharacterIndexType lineCharacterIndex) const noexcept;
	Sci::Line LineFromPositionIndex(Sci::Position pos, Scintilla::LineCharacterIndexType lineCharacterIndex) const noexcept;
	Sci::Line LineFromPositionAfter(Sci::Line line, Sci::Position length) const noexcept;

	int SCI_METHOD SetLevel(Sci_Line line, int level) override;
	int SCI_METHOD GetLevel(Sci_Line line) const noexcept override;
	Scintilla::FoldLevel GetFoldLevel(Sci_Position line) const noexcept;
	void ClearLevels();
	Sci::Line GetLastChild(Sci::Line lineParent, Scintilla::FoldLevel level = Scintilla::FoldLevel::None, Sci::Line lastLine = -1);
	Sci::Line GetFoldParent(Sci::Line line) const noexcept;
	void GetHighlightDelimiters(HighlightDelimiter &highlightDelimiter, Sci::Line line, Sci::Line lastLine);

	Sci::Position ExtendWordSelect(Sci::Position pos, int delta, bool onlyWordCharacters = false) const noexcept;
	Sci::Position NextWordStart(Sci::Position pos, int delta) const noexcept;
	Sci::Position NextWordEnd(Sci::Position pos, int delta) const noexcept;
	Sci_Position SCI_METHOD Length() const noexcept override {
		return cb.Length();
	}
	Sci::Position LengthNoExcept() const noexcept {
		return cb.Length();
	}
	void Allocate(Sci::Position newSize) {
		cb.Allocate(newSize);
	}

	void ExtractCharacter(Sci::Position position, CharacterWideInfo &charInfo) const noexcept;

	bool IsWordStartAt(Sci::Position pos) const noexcept;
	bool IsWordEndAt(Sci::Position pos) const noexcept;
	bool IsWordAt(Sci::Position start, Sci::Position end) const noexcept;

	bool MatchesWordOptions(Scintilla::FindOption flags, Sci::Position pos, Sci::Position length) const noexcept;
	bool HasCaseFolder() const noexcept;
	void SetCaseFolder(std::unique_ptr<CaseFolder> pcf_) noexcept;
	Sci::Position FindText(Sci::Position minPos, Sci::Position maxPos, const char *search, Scintilla::FindOption flags, Sci::Position *length);
	const char *SubstituteByPosition(const char *text, Sci::Position *length);
	Scintilla::LineCharacterIndexType LineCharacterIndex() const noexcept;
	void AllocateLineCharacterIndex(Scintilla::LineCharacterIndexType lineCharacterIndex);
	void ReleaseLineCharacterIndex(Scintilla::LineCharacterIndexType lineCharacterIndex);
	Sci::Line LinesTotal() const noexcept {
		return cb.Lines();
	}
	void AllocateLines(Sci::Line lines);

	void SetDefaultCharClasses(bool includeWordClass) noexcept;
	void SetCharClasses(const unsigned char *chars, CharacterClass newCharClass) noexcept;
	void SetCharClassesEx(const unsigned char *chars, size_t length) noexcept;
	int GetCharsOfClass(CharacterClass characterClass, unsigned char *buffer) const noexcept;
#if 0
	void SetCharacterCategoryOptimization(int countCharacters);
	int CharacterCategoryOptimization() const noexcept;
#endif
	void SCI_METHOD StartStyling(Sci_Position position) noexcept override;
	bool SCI_METHOD SetStyleFor(Sci_Position length, int style) override;
	bool SCI_METHOD SetStyles(Sci_Position length, const unsigned char *styles) override;
	Sci::Position GetEndStyled() const noexcept {
		return endStyled;
	}
	void EnsureStyledTo(Sci::Position pos);
	void StyleToAdjustingLineDuration(Sci::Position pos);
	void LexerChanged(bool hasStyles_);
	bool EnableUrlHighlight() const noexcept;
	void HighlightUrl(Sci_PositionU startPos, Sci_Position lengthDoc, const uint32_t (&urlIgnoreStyle)[8]);
	int GetStyleClock() const noexcept {
		return styleClock;
	}
	void IncrementStyleClock() noexcept;
	void SCI_METHOD DecorationSetCurrentIndicator(int indicator) noexcept override;
	void SCI_METHOD DecorationFillRange(Sci_Position position, int value, Sci_Position fillLength) override;
	LexInterface *GetLexInterface() const noexcept;
	void SetLexInterface(std::unique_ptr<LexInterface> pLexInterface) noexcept;

	void SetViewState(void *view, ViewStateShared pVSS) noexcept;
	ViewStateShared GetViewState(void *view) const noexcept;
	void TruncateUndoComments(int action);

	int SCI_METHOD SetLineState(Sci_Line line, int state) override;
	int SCI_METHOD GetLineState(Sci_Line line) const noexcept override;
	void SCI_METHOD ChangeLexerState(Sci_Position start, Sci_Position end) override;

	StyledText MarginStyledText(Sci::Line line) const noexcept;
	void MarginSetStyle(Sci::Line line, int style);
	void MarginSetStyles(Sci::Line line, const unsigned char *styles);
	void MarginSetText(Sci::Line line, const char *text);
	void MarginClearAll();

	StyledText AnnotationStyledText(Sci::Line line) const noexcept;
	void AnnotationSetText(Sci::Line line, const char *text);
	void AnnotationSetStyle(Sci::Line line, int style);
	void AnnotationSetStyles(Sci::Line line, const unsigned char *styles);
	int AnnotationLines(Sci::Line line) const noexcept;
	void AnnotationClearAll();

	StyledText EOLAnnotationStyledText(Sci::Line line) const noexcept;
	void EOLAnnotationSetStyle(Sci::Line line, int style);
	void EOLAnnotationSetText(Sci::Line line, const char *text);
	void EOLAnnotationClearAll();

	bool AddWatcher(DocWatcher *watcher, void *userData);
	bool RemoveWatcher(DocWatcher *watcher, void *userData) noexcept;

	CharacterClass WordCharacterClass(unsigned int ch) const noexcept {
		return GetCharacterClass(ch);
	}
	bool IsWordPartSeparator(unsigned int ch) const noexcept;
	Sci::Position WordPartLeft(Sci::Position pos) const noexcept;
	Sci::Position WordPartRight(Sci::Position pos) const noexcept;
	Sci::Position ExtendStyleRange(Sci::Position pos, int delta, bool singleLine = false) const noexcept;
	bool IsWhiteLine(Sci::Line line) const noexcept;
	Sci::Position ParaUp(Sci::Position pos) const noexcept;
	Sci::Position ParaDown(Sci::Position pos) const noexcept;
	int IndentSize() const noexcept {
		return actualIndentInChars;
	}
	Sci::Position BraceMatch(Sci::Position position, Sci::Position startPos) const noexcept;

private:
#if defined(NP2_RUNTIME_SIMD)
	friend struct EditorSimd;
	Sci::Position BraceMatchSSE2(Sci::Position position, Sci::Position startPos) const noexcept;
	Sci::Position BraceMatchAVX2(Sci::Position position, Sci::Position startPos) const noexcept;
	Sci::Position BraceMatchAVX512(Sci::Position position, Sci::Position startPos) const noexcept;
	static decltype(&Document::BraceMatch) braceMatchImpl;
#endif
	void NotifyModifyAttempt() noexcept;
	void NotifySavePoint(bool atSavePoint) noexcept;
	void NotifyGroupCompleted() noexcept;
	void NotifyModified(DocModification mh);
};

class DelaySavePoint {
	Document *pdoc;
public:
	explicit DelaySavePoint(Document *pdoc_) noexcept : pdoc{pdoc_} {
		pdoc->BeginDelaySavePoint();
	}
	~DelaySavePoint() {
		pdoc->EndDelaySavePoint();
	}
};

class UndoGroup {
	Document *pdoc;
	bool groupNeeded;
public:
	explicit UndoGroup(Document *pdoc_, bool groupNeeded_ = true) noexcept :
		pdoc(pdoc_), groupNeeded(groupNeeded_) {
		if (groupNeeded) {
			pdoc->BeginUndoAction();
		}
	}
	// Deleted so UndoGroup objects can not be copied.
	UndoGroup(const UndoGroup &) = delete;
	UndoGroup(UndoGroup &&) = delete;
	void operator=(const UndoGroup &) = delete;
	UndoGroup &operator=(UndoGroup &&) = delete;
	~UndoGroup() {
		if (groupNeeded) {
			pdoc->EndUndoAction();
		}
	}
};


/**
 * To optimise processing of document modifications by DocWatchers, a hint is passed indicating the
 * scope of the change.
 * If the DocWatcher is a document view then this can be used to optimise screen updating.
 */
class DocModification {
public:
	Scintilla::ModificationFlags modificationType;
	Sci::Position position;
	Sci::Position length;
	Sci::Line linesAdded;	/**< Negative if lines deleted. */
	const char *text;	/**< Only valid for changes to text, not for changes to style. */
	Sci::Line line = 0;
	Scintilla::FoldLevel foldLevelNow = Scintilla::FoldLevel::None;
	Scintilla::FoldLevel foldLevelPrev = Scintilla::FoldLevel::None;
	Sci::Line annotationLinesAdded = 0;
	Sci::Position token = 0;
	Sci::Position newPos = -1;	/**< Reasonable new caret position after undo or redo. */

	explicit DocModification(Scintilla::ModificationFlags modificationType_, Sci::Position position_ = 0, Sci::Position length_ = 0,
		Sci::Line linesAdded_ = 0, const char *text_ = nullptr, Sci::Line line_ = 0, Sci::Position newPos_ = -1) noexcept :
		modificationType(modificationType_),
		position(position_),
		length(length_),
		linesAdded(linesAdded_),
		text(text_),
		line(line_),
		newPos(newPos_) {}

	DocModification(Scintilla::ModificationFlags modificationType_, const Action &act, Sci::Line linesAdded_ = 0) noexcept :
		modificationType(modificationType_),
		position(act.position),
		length(act.lenData),
		linesAdded(linesAdded_),
		text(act.data) {}
};

/**
 * A class that wants to receive notifications from a Document must be derived from DocWatcher
 * and implement the notification methods. It can then be added to the watcher list with AddWatcher.
 */
class DocWatcher {
public:
	virtual ~DocWatcher() = default;

	virtual void NotifyModifyAttempt(Document *doc, void *userData) noexcept = 0;
	virtual void NotifySavePoint(Document *doc, void *userData, bool atSavePoint) noexcept = 0;
	virtual void NotifyModified(Document *doc, DocModification mh, void *userData) = 0;
	virtual void NotifyDeleted(Document *doc, void *userData) noexcept = 0;
	virtual void NotifyStyleNeeded(Document *doc, void *userData, Sci::Position endPos) = 0;
	virtual void NotifyErrorOccurred(Document *doc, void *userData, Scintilla::Status status) noexcept = 0;
	virtual void NotifyGroupCompleted(Document *doc, void *userData) noexcept = 0;
};

}
