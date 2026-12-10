// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] UZDoom's script menus on FUA's DMenu, after its menu.cpp and menudef.cpp: the Menu natives and ui overrides, script option menus MENUDEF builds, and the menus a script may open.

#include <vector>

#include "c_cvars.h"
#include "d_event.h"
#include "d_gui.h"
#include "doomstat.h"
#include "i_input.h"
#include "s_sound.h"
#include "sc_man.h"
#include "utf8.h"
#include "v_font.h"
#include "v_text.h"
#include "v_video.h"
#include "textures/textures.h"
#include "menu/menu.h"
#include "features/global-header/zx_globalheader.h"
#include "features/global-header/computation/globalheader_compute.h"
#include "features/decorate-uzdoom/computation/actionparams_compute.h"
#include "features/sound-overlap/computation/sound_overlap_compute.h"

// [rc4l] A MENUDEF menu as a script object, as UZDoom's are.
class DMenuDescriptor : public DObject
{
	DECLARE_CLASS(DMenuDescriptor, DObject)
public:
	FName mMenuName;
	FString mNetgameMessage;
	PClass *mClass = nullptr;
	FFont *mTooltipFont = nullptr;
};

IMPLEMENT_CLASS(DMenuDescriptor)

// [rc4l] A script option menu's MENUDEF block, its items script objects.
class DOptionMenuDescriptor : public DMenuDescriptor
{
	DECLARE_CLASS(DOptionMenuDescriptor, DMenuDescriptor)
public:
	TArray<DObject *> mItems;
	FString mTitle;
	int mSelectedItem = -1;
	int mDrawTop = 0;
	int mScrollTop = 0;
	int mScrollPos = 0;
	int mIndent = 0;
	int mPosition = 0;
	bool mDontDim = false;
	bool mDontBlur = false;
	bool mAnimatedTransition = false;
	bool mAnimated = false;
	FFont *mFont = nullptr;

	size_t PropagateMark() override
	{
		for (DObject *&item : mItems) GC::Mark(item);
		return Super::PropagateMark() + mItems.Size() * sizeof(DObject *);
	}
};

IMPLEMENT_CLASS(DOptionMenuDescriptor)

// [rc4l] The fields UZDoom's script menu items share, which MENUDEF's Tooltip sets.
class DMenuItemBase : public DObject
{
	DECLARE_CLASS(DMenuItemBase, DObject)
public:
	FString mTooltip;
	double mXpos = 0;
	double mYpos = 0;
	FName mAction;
	int mEnabled = 0;
};

IMPLEMENT_CLASS(DMenuItemBase)

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/zscript.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/core/types.h"
#include "features/zscript/engine/events.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/interface/scriptcall.h"
#include "features/zscript/computation/menus_compute.h"
#include "features/zscript/computation/scriptcvar_compute.h"

namespace zs {

namespace {

TMap<FName, DOptionMenuDescriptor *> ScriptDescriptors;
TMap<FName, bool> ModMenus;
DObject *MenuDelegate = nullptr;

void MarkScriptMenus()
{
	TMap<FName, DOptionMenuDescriptor *>::Iterator it(ScriptDescriptors);
	TMap<FName, DOptionMenuDescriptor *>::Pair *pair;
	while (it.NextPair(pair)) GC::Mark(pair->Value);
	GC::Mark(MenuDelegate);
}

// [rc4l] A script class of the library's, or null while no scripts are loaded.
PClass *LibraryClass(const char *name)
{
	return ScriptsLoaded() ? PClass::FindClass(name) : nullptr;
}

// [rc4l] The Init MENUDEF builds an item with, null for an internal class whose Init is protected, as UZDoom skips them.
PFunction *ItemInit(PClass *cls)
{
	PFunction *func = dyn_cast<PFunction>(cls->FindSymbol("Init", true));
	return func != nullptr && !(func->Variants[0].Flags & (VARF_Protected | VARF_Private)) ? func : nullptr;
}

// [rc4l] The script item class a MENUDEF keyword names, null when it names none.
PClass *ItemClass(const char *keyword)
{
	PClass *base = LibraryClass("OptionMenuItem");
	PClass *cls = base != nullptr ? PClass::FindClass(ComputeMenuItemClassName(keyword).c_str()) : nullptr;
	return cls != nullptr && cls->IsDescendantOf(base) && ItemInit(cls) != nullptr ? cls : nullptr;
}

void DestroyDescriptor(DOptionMenuDescriptor *desc)
{
	for (DObject *item : desc->mItems) if (item != nullptr) item->Destroy();
	desc->mItems.Clear();
	desc->Destroy();
}

// [rc4l] Calls the override self's class has of a script virtual, declared by declaring.
void CallVirtual(DObject *self, const char *declaring, const char *name, VMValue *params, int count)
{
	VMFunction *base = FindBaseVirtual(declaring, name);
	if (base == nullptr) return;
	CallScript(self->GetClass()->Virtuals[base->VirtualIndex], params, count, nullptr, 0, self->GetClass(), ScriptCallKind::Class, name);
}

// [rc4l] Whether a script may open the named menu: one its mod defined, by MENUDEF or as a script menu class.
bool MayOpen(FName name)
{
	if (ScriptDescriptors.CheckKey(name) != nullptr || ModMenus.CheckKey(name) != nullptr) return true;
	PClass *cls = PClass::FindClass(name);
	if (cls != nullptr && cls->bRuntimeClass && cls->IsDescendantOf(RUNTIME_CLASS(DMenu))) return true;
	Printf(TEXTCOLOR_ORANGE "A script tried to open the menu %s, and FUA lets a script open only its own mod's menus.\n", name.GetChars());
	return false;
}

event_t GuiEventOf(const FUiEvent &e)
{
	const GuiEventData d = ComputeGuiEventData({ e.Type, e.KeyChar, e.MouseX, e.MouseY, e.IsShift, e.IsCtrl, e.IsAlt });
	event_t ev = {};
	ev.type = EV_GUI_Event;
	ev.subtype = BYTE(d.Subtype);
	ev.data1 = SWORD(d.Data1);
	ev.data2 = SWORD(d.Data2);
	ev.data3 = SWORD(d.Data3);
	return ev;
}

// [rc4l] One MENUDEF item built as UZDoom's generic parser builds it, by its class's Init and the arguments that takes.
void AddItem(::FScanner &sc, DOptionMenuDescriptor *desc)
{
	PClass *cls = ItemClass(sc.String);
	if (cls == nullptr) sc.ScriptError("Unknown keyword '%s'", sc.String);
	PFunction *func = ItemInit(cls);
	const auto &args = func->Variants[0].Proto->ArgumentTypes;
	const auto &argflags = func->Variants[0].ArgFlags;
	TArray<VMValue> params;
	params.Push(VMValue((DObject *)nullptr));
	unsigned start = 1;
	if (args.Size() > 1 && args[1] == NewPointer(PClass::FindClass("OptionMenuDescriptor")))
	{
		params.Push(VMValue(desc));
		start = 2;
	}
	PType *cvarType = NewPointer(NewStruct("CVar", nullptr, true));
	std::vector<FString> strings;
	strings.reserve(args.Size());
	for (unsigned i = start; i < args.Size(); i++)
	{
		sc.MustGetString();
		PType *type = args[i];
		if (type == TypeString)
		{
			strings.push_back(sc.String);
			params.Push(VMValue(&strings.back()));
		}
		else if (type == TypeName) params.Push(VMValue(FName(sc.String).GetIndex()));
		else if (type == TypeColor) params.Push(VMValue(V_GetColor(nullptr, sc.String)));
		else if (type == TypeFont)
		{
			FFont *font = V_GetFont(sc.String);
			if (font == nullptr) sc.ScriptError("Unknown font %s", sc.String);
			params.Push(VMValue(font));
		}
		else if (type == TypeTextureID)
		{
			FTextureID tex = TexMan.CheckForTexture(sc.String, FTexture::TEX_MiscPatch);
			if (!tex.Exists()) sc.ScriptMessage("Unknown texture %s", sc.String);
			params.Push(VMValue(tex.GetIndex()));
		}
		else if (type->isIntCompatible())
		{
			const MenuIntArg arg = ComputeMenuIntArg(sc.String, V_FindFontColor(sc.String), CR_UNTRANSLATED);
			if (!arg.Ok) sc.ScriptError("Integer expected, got %s", sc.String);
			params.Push(VMValue(type == TypeBool ? int(arg.Value != 0) : arg.Value));
		}
		else if (type->isFloat())
		{
			double value;
			if (!ComputeMenuFloatArg(sc.String, value)) sc.ScriptError("Float expected, got %s", sc.String);
			params.Push(VMValue(value));
		}
		else if (type == cvarType)
		{
			FBaseCVar *cvar = FindCVar(sc.String, nullptr);
			if (cvar != nullptr && zx::zscript::ComputeScriptCVarAccess(cvar->GetName(), cvar->GetFlags()) == zx::zscript::ScriptCVarAccess::None)
			{
				sc.ScriptMessage("A script menu may not use %s", sc.String);
				cvar = nullptr;
			}
			else if (cvar == nullptr && *sc.String)
			{
				if (argflags[i] & VARF_Optional) sc.ScriptMessage("Unknown CVar %s", sc.String);
				else sc.ScriptError("Unknown CVar %s", sc.String);
			}
			params.Push(VMValue((void *)cvar));
		}
		else sc.ScriptError("Invalid parameter type %s for menu item", type->DescriptiveName());

		const bool nextOptional = i + 1 < args.Size() && (argflags[i + 1] & VARF_Optional);
		const MenuArgStep step = ComputeMenuArgStep(sc.CheckString(","), i, args.Size() - 1, nextOptional);
		if (step == MenuArgStep::TooMany) sc.ScriptError("Too many parameters for %s", cls->TypeName.GetChars());
		if (step == MenuArgStep::TooFew) sc.ScriptError("Insufficient parameters for %s", cls->TypeName.GetChars());
		if (step == MenuArgStep::Done) break;
	}

	DObject *item = cls->CreateNew();
	params[0] = VMValue(item);
	VMFunction *init = func->Variants[0].Implementation;
	const unsigned given = params.Size();
	if (init->DefaultArgs.Size() > given) params.Resize(init->DefaultArgs.Size());
	for (unsigned i = given; i < params.Size(); i++) params[i] = init->DefaultArgs[i];
	CallScript(init, params.Data(), params.Size(), nullptr, 0, cls, ScriptCallKind::Class, "Init");
	desc->mItems.Push(item);
	GC::WriteBarrier(desc, item);
}

// [rc4l] An option menu block's body, every item a script object, as UZDoom's ParseOptionMenuBody reads it.
void ParseBody(::FScanner &sc, DOptionMenuDescriptor *desc)
{
	bool tooltipTarget = false;
	sc.MustGetStringName("{");
	while (!sc.CheckString("}"))
	{
		bool item = false;
		sc.MustGetString();
		if (sc.Compare("else")) SkipSubBlock(sc);
		else if (sc.Compare("ifgame"))
		{
			if (!CheckSkipGameBlock(sc)) ParseBody(sc, desc);
		}
		else if (sc.Compare("ifoption"))
		{
			if (!CheckSkipOptionBlock(sc)) ParseBody(sc, desc);
		}
		else if (sc.Compare("Class"))
		{
			sc.MustGetString();
			if (!IsScriptOptionMenuClass(sc.String)) sc.ScriptError("Unknown menu class '%s'", sc.String);
			desc->mClass = PClass::FindClass(sc.String);
		}
		else if (sc.Compare("Title") || sc.Compare("Caption"))
		{
			sc.MustGetString();
			desc->mTitle = sc.String;
		}
		else if (sc.Compare("Position"))
		{
			sc.MustGetNumber();
			desc->mPosition = sc.Number;
		}
		else if (sc.Compare("DefaultSelection"))
		{
			sc.MustGetNumber();
			desc->mSelectedItem = sc.Number;
		}
		else if (sc.Compare("ScrollTop"))
		{
			sc.MustGetNumber();
			desc->mScrollTop = sc.Number;
		}
		else if (sc.Compare("Indent"))
		{
			sc.MustGetNumber();
			desc->mIndent = sc.Number;
		}
		else if (sc.Compare("AnimatedTransition")) desc->mAnimatedTransition = true;
		else if (sc.Compare("Animated")) desc->mAnimated = true;
		else if (sc.Compare("DontDim")) desc->mDontDim = true;
		else if (sc.Compare("DontBlur")) desc->mDontBlur = true;
		else if (sc.Compare("TooltipFont"))
		{
			sc.MustGetString();
			FFont *font = V_GetFont(sc.String);
			if (font != nullptr) desc->mTooltipFont = font;
		}
		else if (sc.Compare("Tooltip"))
		{
			if (!tooltipTarget) sc.ScriptError("Tooltips can only be defined after an option menu widget");
			sc.MustGetString();
			static_cast<DMenuItemBase *>(desc->mItems.Last())->mTooltip = sc.String;
		}
		else
		{
			AddItem(sc, desc);
			item = true;
		}
		tooltipTarget = item;
	}
}

} // namespace

bool IsScriptMenuItem(const char *keyword)
{
	return ItemClass(keyword) != nullptr;
}

bool IsScriptOptionMenuClass(const char *name)
{
	PClass *base = LibraryClass("OptionMenu");
	PClass *cls = base != nullptr ? PClass::FindClass(name) : nullptr;
	return cls != nullptr && cls->IsDescendantOf(base);
}

void ParseScriptOptionMenu(::FScanner &sc, FName name, int position, int scrollTop, int indent)
{
	DOptionMenuDescriptor *desc = new DOptionMenuDescriptor;
	desc->mMenuName = name;
	desc->mFont = BigFont;
	desc->mPosition = position;
	desc->mScrollTop = scrollTop;
	desc->mIndent = indent;
	ForgetScriptMenu(name);
	ScriptDescriptors[name] = desc;
	ParseBody(sc, desc);
}

bool ParseAddScriptOptionMenu(::FScanner &sc, FName name)
{
	DOptionMenuDescriptor **desc = ScriptDescriptors.CheckKey(name);
	if (desc == nullptr) return false;
	ParseBody(sc, *desc);
	return true;
}

void ForgetScriptMenu(FName name)
{
	DOptionMenuDescriptor **desc = ScriptDescriptors.CheckKey(name);
	if (desc == nullptr) return;
	DestroyDescriptor(*desc);
	ScriptDescriptors.Remove(name);
}

void NoteMenuDefined(FName name, bool byMod)
{
	if (byMod) ModMenus[name] = true;
	else ModMenus.Remove(name);
}

bool OpenScriptMenu(FName name, int param)
{
	if (!ScriptsLoaded()) return false;
	DOptionMenuDescriptor **desc = ScriptDescriptors.CheckKey(name);
	if (desc != nullptr)
	{
		PClass *cls = (*desc)->mClass != nullptr ? (*desc)->mClass : PClass::FindClass("OptionMenu");
		DMenu *menu = static_cast<DMenu *>(cls->CreateNew());
		VMValue params[3] = { VMValue(menu), VMValue((DObject *)DMenu::CurrentMenu), VMValue(*desc) };
		CallVirtual(menu, "OptionMenu", "Init", params, 3);
		M_ActivateMenu(menu);
		return true;
	}
	PClass *cls = PClass::FindClass(name);
	if (cls == nullptr || !cls->bRuntimeClass || !cls->IsDescendantOf(RUNTIME_CLASS(DMenu))) return false;
	PClass *generic = PClass::FindClass("GenericMenu");
	if (generic == nullptr || !cls->IsDescendantOf(generic))
	{
		Printf("Attempting to open menu of unknown type '%s'\n", name.GetChars());
		return true;
	}
	DMenu *menu = static_cast<DMenu *>(cls->CreateNew());
	VMValue params[2] = { VMValue(menu), VMValue((DObject *)DMenu::CurrentMenu) };
	CallVirtual(menu, "GenericMenu", "Init", params, 2);
	M_ActivateMenu(menu);
	return true;
}

void ResetScriptMenus()
{
	static bool marking = false;
	if (!marking)
	{
		GC::AddMarkerFunc(MarkScriptMenus);
		marking = true;
	}
	ForgetScriptMenus();
	PClass *delegate = LibraryClass("DoomMenuDelegate");
	if (delegate != nullptr) MenuDelegate = delegate->CreateNew();
}

void ShiftScriptMenusDown(int off)
{
	TMap<FName, DOptionMenuDescriptor *>::Iterator it(ScriptDescriptors);
	TMap<FName, DOptionMenuDescriptor *>::Pair *pair;
	while (it.NextPair(pair)) pair->Value->mPosition = zx::ComputeShiftedOptionMenuPosition(pair->Value->mPosition, off);
}

void ForgetScriptMenus()
{
	std::vector<DMenu *> open;
	bool scripted = false;
	for (DMenu *m = DMenu::CurrentMenu; m != nullptr; m = m->mParentMenu)
	{
		open.push_back(m);
		scripted |= m->GetClass()->bRuntimeClass;
	}
	if (scripted)
	{
		M_ClearMenus();
		for (DMenu *m : open) if (!(m->ObjectFlags & OF_EuthanizeMe)) m->Destroy();
	}
	TMap<FName, DOptionMenuDescriptor *>::Iterator it(ScriptDescriptors);
	TMap<FName, DOptionMenuDescriptor *>::Pair *pair;
	while (it.NextPair(pair)) DestroyDescriptor(pair->Value);
	ScriptDescriptors.Clear();
	ModMenus.Clear();
	if (MenuDelegate != nullptr) MenuDelegate->Destroy();
	MenuDelegate = nullptr;
}

FUiEvent UiEventOf(const event_t &ev)
{
	const UiEventFields f = ComputeUiEventFields(ev.subtype, ev.data1, ev.data2, ev.data3);
	FUiEvent e = { f.Type, FString(), f.KeyChar, f.MouseX, f.MouseY, f.IsShift, f.IsCtrl, f.IsAlt };
	if (f.Type == EV_GUI_Char) e.KeyString = MakeUTF8(f.KeyChar);
	else if (f.Type >= EV_GUI_KeyDown && f.Type <= EV_GUI_KeyUp && f.KeyChar > 0) e.KeyString = FString(char(f.KeyChar));
	return e;
}

bool MenuUiEvent(DMenu *menu, const event_t *ev, int &handled)
{
	if (!(menu->GetClass()->ScriptOverrides & SO_MenuUiEvent)) return false;
	FUiEvent e = UiEventOf(*ev);
	return RunUiOverride(menu, SO_MenuUiEvent, { (const void *)&e }, &handled);
}

bool MenuInputEvent(DMenu *menu, const event_t *ev, int &handled)
{
	if (!(menu->GetClass()->ScriptOverrides & SO_MenuInputEvent)) return false;
	FInputEvent e = InputEventOf(*ev);
	return RunUiOverride(menu, SO_MenuInputEvent, { (const void *)&e }, &handled);
}


DEFINE_FIELD(DMenu, mParentMenu)
DEFINE_FIELD(DMenu, mMouseCapture)
DEFINE_FIELD(DMenu, mBackbuttonSelected)
DEFINE_FIELD(DMenu, DontDim)
DEFINE_FIELD(DMenu, DontBlur)
DEFINE_FIELD(DMenu, AnimatedTransition)
DEFINE_FIELD(DMenu, Animated)
DEFINE_FIELD(DMenu, mCurrentTooltip)
DEFINE_FIELD(DMenu, mTooltipScrollTimer)
DEFINE_FIELD(DMenu, mTooltipScrollOffset)
DEFINE_FIELD(DMenu, mTooltipFont)
DEFINE_FIELD(DMenu, DrawTooltips)

DEFINE_ACTION_FUNCTION(DMenu, MenuTime)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(DMenu::MenuTime);
}

DEFINE_ACTION_FUNCTION(DMenu, GetCurrentMenu)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_OBJECT(DMenu::CurrentMenu);
}

DEFINE_ACTION_FUNCTION(DMenu, SetMenu)
{
	PARAM_PROLOGUE;
	PARAM_NAME(menu);
	PARAM_INT(menuParam);
	if (MayOpen(menu)) M_SetMenu(menu, menuParam);
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, StartMessage)
{
	PARAM_PROLOGUE;
	PARAM_STRING(message);
	PARAM_INT(mode);
	PARAM_NAME(action);
	M_StartMessage(message.GetChars(), mode, action == NAME_None || MayOpen(action) ? action : FName(NAME_None));
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, SetMouseCapture)
{
	PARAM_PROLOGUE;
	PARAM_BOOL(on);
	if (on) I_SetMouseCapture();
	else I_ReleaseMouseCapture();
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, Close)
{
	PARAM_SELF_PROLOGUE(DMenu);
	// [rc4l] Only the menu on top closes, as closing one under it would drop the menus above.
	if (self == DMenu::CurrentMenu) self->Close();
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, ActivateMenu)
{
	PARAM_SELF_PROLOGUE(DMenu);
	M_ActivateMenu(self);
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, MenuEvent)
{
	PARAM_SELF_PROLOGUE(DMenu);
	PARAM_INT(mkey);
	PARAM_BOOL(fromcontroller);
	UiBaseScope base(self, SO_MenuEvent);
	ACTION_RETURN_BOOL(self->MenuEvent(mkey, fromcontroller));
}

DEFINE_ACTION_FUNCTION(DMenu, OnUIEvent)
{
	PARAM_SELF_PROLOGUE(DMenu);
	PARAM_POINTER(ev, FUiEvent);
	if (ev == nullptr) ThrowAbortException(X_READ_NIL, nullptr);
	event_t gui = GuiEventOf(*ev);
	UiBaseScope base(self, SO_MenuUiEvent);
	ACTION_RETURN_BOOL(self->Responder(&gui));
}

DEFINE_ACTION_FUNCTION(DMenu, MouseEvent)
{
	PARAM_SELF_PROLOGUE(DMenu);
	PARAM_INT(type);
	PARAM_INT(x);
	PARAM_INT(y);
	UiBaseScope base(self, SO_MenuMouseEvent);
	ACTION_RETURN_BOOL(self->MouseEvent(type, x, y));
}

DEFINE_ACTION_FUNCTION(DMenu, MouseEventBack)
{
	PARAM_SELF_PROLOGUE(DMenu);
	PARAM_INT(type);
	PARAM_INT(x);
	PARAM_INT(y);
	ACTION_RETURN_BOOL(self->MouseEventBack(type, x, y));
}

DEFINE_ACTION_FUNCTION(DMenu, DrawBackButton)
{
	PARAM_SELF_PROLOGUE(DMenu);
	UiBaseScope base(self, SO_MenuDrawer);
	self->Drawer();
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, Ticker)
{
	PARAM_SELF_PROLOGUE(DMenu);
	UiBaseScope base(self, SO_MenuTicker);
	self->Ticker();
	return 0;
}

DEFINE_ACTION_FUNCTION(DMenu, TranslateKeyboardEvents)
{
	PARAM_SELF_PROLOGUE(DMenu);
	UiBaseScope base(self, SO_MenuTranslateKeys);
	ACTION_RETURN_BOOL(self->TranslateKeyboardEvents());
}


DEFINE_FIELD(DMenuDescriptor, mMenuName)
DEFINE_FIELD(DMenuDescriptor, mNetgameMessage)
DEFINE_FIELD(DMenuDescriptor, mClass)
DEFINE_FIELD(DMenuDescriptor, mTooltipFont)

DEFINE_FIELD(DOptionMenuDescriptor, mItems)
DEFINE_FIELD(DOptionMenuDescriptor, mTitle)
DEFINE_FIELD(DOptionMenuDescriptor, mSelectedItem)
DEFINE_FIELD(DOptionMenuDescriptor, mDrawTop)
DEFINE_FIELD(DOptionMenuDescriptor, mScrollTop)
DEFINE_FIELD(DOptionMenuDescriptor, mScrollPos)
DEFINE_FIELD(DOptionMenuDescriptor, mIndent)
DEFINE_FIELD(DOptionMenuDescriptor, mPosition)
DEFINE_FIELD(DOptionMenuDescriptor, mDontDim)
DEFINE_FIELD(DOptionMenuDescriptor, mDontBlur)
DEFINE_FIELD(DOptionMenuDescriptor, mAnimatedTransition)
DEFINE_FIELD(DOptionMenuDescriptor, mAnimated)
DEFINE_FIELD(DOptionMenuDescriptor, mFont)

DEFINE_FIELD(DMenuItemBase, mTooltip)
DEFINE_FIELD(DMenuItemBase, mXpos)
DEFINE_FIELD(DMenuItemBase, mYpos)
DEFINE_FIELD(DMenuItemBase, mAction)
DEFINE_FIELD(DMenuItemBase, mEnabled)

DEFINE_ACTION_FUNCTION(DMenuDescriptor, GetDescriptor)
{
	PARAM_PROLOGUE;
	PARAM_NAME(name);
	DOptionMenuDescriptor **desc = ScriptDescriptors.CheckKey(name);
	ACTION_RETURN_OBJECT(desc != nullptr ? *desc : nullptr);
}


DEFINE_FIELD_X(UiEvent, FUiEvent, Type)
DEFINE_FIELD_X(UiEvent, FUiEvent, KeyString)
DEFINE_FIELD_X(UiEvent, FUiEvent, KeyChar)
DEFINE_FIELD_X(UiEvent, FUiEvent, MouseX)
DEFINE_FIELD_X(UiEvent, FUiEvent, MouseY)
DEFINE_FIELD_X(UiEvent, FUiEvent, IsShift)
DEFINE_FIELD_X(UiEvent, FUiEvent, IsCtrl)
DEFINE_FIELD_X(UiEvent, FUiEvent, IsAlt)

DEFINE_GLOBAL_NAMED(::OptionSettings, OptionMenuSettings)
DEFINE_GLOBAL_NAMED(::SmallFont, NewSmallFont)
DEFINE_GLOBAL_NAMED(::ConFont, NewConsoleFont)
DEFINE_GLOBAL_NAMED(MenuDelegate, menuDelegate)

// [rc4l] An OPTIONVALUE or OPTIONSTRING group's entry, null past its end.
static const FOptionValues::Pair *OptionValue(FName group, int index)
{
	FOptionValues **values = ::OptionValues.CheckKey(group);
	return values != nullptr && index >= 0 && unsigned(index) < (*values)->mValues.Size() ? &(*values)->mValues[index] : nullptr;
}

DEFINE_ACTION_FUNCTION(_OptionValues, GetCount)
{
	PARAM_PROLOGUE;
	PARAM_NAME(group);
	FOptionValues **values = ::OptionValues.CheckKey(group);
	ACTION_RETURN_INT(values != nullptr ? int((*values)->mValues.Size()) : 0);
}

DEFINE_ACTION_FUNCTION(_OptionValues, GetValue)
{
	PARAM_PROLOGUE;
	PARAM_NAME(group);
	PARAM_INT(index);
	const FOptionValues::Pair *value = OptionValue(group, index);
	ACTION_RETURN_FLOAT(value != nullptr ? value->Value : 0.0);
}

DEFINE_ACTION_FUNCTION(_OptionValues, GetTextValue)
{
	PARAM_PROLOGUE;
	PARAM_NAME(group);
	PARAM_INT(index);
	const FOptionValues::Pair *value = OptionValue(group, index);
	ACTION_RETURN_STRING(value != nullptr ? value->TextValue : FString());
}

DEFINE_ACTION_FUNCTION(_OptionValues, GetText)
{
	PARAM_PROLOGUE;
	PARAM_NAME(group);
	PARAM_INT(index);
	const FOptionValues::Pair *value = OptionValue(group, index);
	ACTION_RETURN_STRING(value != nullptr ? value->Text : FString());
}

// [rc4l] FUA's option values carry no tooltips.
DEFINE_ACTION_FUNCTION(_OptionValues, GetTooltip)
{
	PARAM_PROLOGUE;
	PARAM_NAME(group);
	PARAM_INT(index);
	ACTION_RETURN_STRING(FString());
}

// [rc4l] How far FUA's tab bar pushes the menus down, which a script menu's title moves by too.
DEFINE_ACTION_FUNCTION(_MenuDelegateBase, fua_MenuHeaderOffset)
{
	PARAM_PROLOGUE;
	ACTION_RETURN_INT(zx::GlobalHeader_MenuOffsetY());
}

// [rc4l] FUA's cvars keep no description, which UZDoom's menu search reads.
DEFINE_ACTION_FUNCTION(_OptionMenuItemOption, SetCVarDescription)
{
	PARAM_PROLOGUE;
	return 0;
}

// [rc4l] A sound with no place, played here and sent on by a server to its clients, without UZDoom's start time.
DEFINE_ACTION_FUNCTION(DObject, S_StartSound)
{
	PARAM_PROLOGUE;
	PARAM_INT(id);
	PARAM_INT(channel);
	PARAM_INT(flags);
	PARAM_FLOAT(volume);
	PARAM_FLOAT(attenuation);
	PARAM_FLOAT(pitch);
	S_Sound(ComputeStartSoundChannel(channel, flags), FSoundID(id), float(volume), float(attenuation), true, ComputeStartSoundPitch(float(pitch)));
	return 0;
}

} // namespace zs
