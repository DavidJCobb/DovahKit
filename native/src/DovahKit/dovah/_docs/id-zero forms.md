[init-item-impl]: ./engine%20code%20transliterations/how%20the%20game%20initializes%20forms%20post-load.txt
[handle-record]: ./engine%20code%20transliterations/how%20the%20game%20loads%20forms%20-%20main%20loader%20function.txt
[register-form]: ./engine%20code%20transliterations/how%20the%20game%20loads%20forms%20-%20main%20loader%20function.txt
[set-form-id]: ./engine%20code%20transliterations/how%20forms%20set%20their%20form%20IDs.txt

# ID-zero forms

What happens if a form is given form ID zero? You might expect that the form just doesn't load, but the answer is more complicated. Forms *are* allowed to have ID zero, but several parts of the game engine assume that forms never actually *will* have ID zero. From here on out, these will be referred to as **ID-zero forms**.

## Engine behavior

### Known rules

In brief, with explanatory footnotes:

* Forms are allowed to have ID zero.
* ID-zero forms cannot be looked up by their form ID.[^no-id-zero-lookups]
* ID-zero forms cannot be used by other forms.[^form-uses-are-by-id]
* ID-zero forms can use other forms.[^id-zero-forms-can-be-users]
* Records with form ID zero don't (necessarily) override other records with ID zero; therefore multiple totally unrelated ID-zero forms can exist at the same time (i.e. **this specific form ID can belong to multiple forms at once**).
  * Singleton forms are an exception to this: only one instance of a singleton form can exist, and an ID-zero record for a singleton form will always override the previously seen record for that form.[^id-zero-singleton-logic] *However*, a singleton record with ID zero skips all override-related validation.[^id-zero-singleton-override-logic]
* An ID-zero form can be looked up by its editor ID, if the game retains editor IDs for forms of its type.[^id-zero-editor-id]

[^no-id-zero-lookups]: The game engine maintains a map of form IDs to form pointers. [Form ID zero is never added to this map, even if an existing form has its ID changed to zero.][set-form-id]

[^form-uses-are-by-id]: Form uses are serialized as form IDs. At run-time, the game first loads all forms' records, reading those form IDs into `union`s of form IDs and form pointers. Then, later, the game calls the virtual `InitItemImpl` function on all forms to convert those unions from form IDs into form pointers using form ID lookups[^no-id-zero-lookups] (and `dynamic_cast`ing the result to get pointers of the correct form type). For the vast majority of forms, `InitItemImpl` is called [at the end of the load process][init-item-impl]; for refs, the function is called at some later point in time.

[^id-zero-forms-can-be-users]: All forms besides refs are stored in forms-of-type arrays on `TESDataHandler`. (See [`TESDataHandler::RegisterForm`][register-form].) All non-ref `InitItemImpl` calls are made [via those arrays][init-item-impl].

[^id-zero-singleton-logic]: When [`TESDataHandler::HandleRecord`][handle-record] is dealing with a singleton form type (i.e. DOBJ, NAVI), it accesses the singleton *as* a singleton rather than by form ID. Therefore even if its caller failed to look up a pre-existing singleton by form ID (to pass in as `Arg3`), this function will still end up feeding the record into the singleton. In turn, the singleton ends up executing `TESFile::SetUpFormFromRecordHeader`, which changes the singleton's form ID to zero.

[^id-zero-singleton-override-logic]: Within [`TESDataHandler::HandleRecord`][handle-record], an ID-zero singleton record isn't treated as an override (because the caller will have failed to look the singleton up by form ID zero[^no-id-zero-lookups]) and therefore skips from early in the function down to `lAfterPartialParentHandling`. Here, the record will be treated as injected unless it's in the file with load order prefix 0. This means that partial ID-zero singleton records will be discarded from all files other than the one with load order prefix 0x00 (because injected partial non-override records are discarded); partial ID-zero singleton records contained in *that* file will have the "partial" flag stripped and then load as normal. Additionally, ID-zero singleton records wont' call the Rule-of-One functions (since the code at `lHandleOverride` is skipped), though for singletons those functions are no-ops anyway.

[^id-zero-editor-id]: THe game maintains a map of editor IDs to form pointers. [`TESForm::SetFormID`][set-form-id] does not remove a form from this map if the form ID is changed to zero.

Some implications:

* The `CenterOnCell` console command looks up cells by editor ID; therefore it should be possible to at least *attempt* to COC to an ID-zero cell, though I can't promise it'll actually load properly.
* The `CenterOnWorld` console command looks up worldspaces by editor ID; therefore it should be possible to at least *attempt* to COW to an ID-zero worldspace, though I can't promise it'll actually load properly.

### Expectations

* Any form whose form ID is written into the savegame, for any reason, cannot safely have form ID zero.[^id-zero-not-savegame-stable]
* A form that can promote refs to persistent cannot safely have form ID zero.[^ExtraPromotedRef]
  * ACHR
    * Refs may be promoted by an `Actor` for reasons related to magic, with a call at LE offset `66DAF0+133`.
    * Refs may be promoted by an `Actor` for reasons not yet known, with a call at LE offset `73E570+AD`.
  * CELL
    * Large refs may be promoted by a cell with a call at LE offset `4AD090+168`.
  * QUST
    * Refs in a reference alias are promoted to persistent, with the quest treated as the promoter. There are several call sites. involved.
* Several pieces of the game's code attempt to load a form on demand by seeking to or iterating a child record, [handling that record][handle-record], and then attempting to look up the newly-loaded form by its form ID. These pieces of code will mishandle ID-zero forms. These places include:
  * LE `45B830+4B0`
  * LE `45FE90+14F`, used to load refs so that the caller can promote them to persistent on behalf of a quest.
    * Must be passed some description of the ref's containing cell, either in the form of the cell's form ID, or the worldspace's form ID and the cell's grid coordinates. If the cell-or-world form ID can't be looked up[^no-id-zero-lookups], then this function will fail to load the ref and abort early.
    * Must be passed the form ID of the desired ref to load. Seeks to the child/descendant record (of the found cell) with the same form ID (ignoring load prefix), loads the record, and then tries to look the REFR up by form ID.[^no-id-zero-lookups] Thus the function will load an ID-zero ref but fail to return that ref to its caller.
* ID-zero forms should not be placed in TES4/ONAM, partly because non-singleton ID-zero forms cannot be overridden, and partly because ONAM-related code assumes that refs will never be ID-zero forms.[^id-zero-onam]

[^id-zero-not-savegame-stable]: Form uses within the savegame are serialized using three-byte IDs. These IDs are derived from a form's ID; therefore ID-zero forms are not distinguishable within a savegame.

[^ExtraPromotedRef]: A ref tracks what other forms are promoting it to persistent via `ExtraPromotedRef`, which maintains a `BSTArray<TESForm*>` at run-time. The forms in this array are serialized by form ID.[^id-zero-not-savegame-stable]

[^id-zero-onam]: `TESObjectCELL::LoadChildrenFromFile` skips the call to `TESDataHandler::HandleRecord` if the current `TESFile` was the most recently loaded one to list the ref's form ID in TES4/ONAM *and* if the ref can be looked up by its form ID.[^no-id-zero-lookups]


## DovahKit implementation

As of this writing, DovahKit refuses to load any file containing an ID-zero record. For game-accurate behavior, we need to make the following changes:

* `file_load_order` needs to store two `std::vector<form_stub*>`s: one for all ID-zero forms, and one for ID-zero forms created or overridden by the active file. (Remember: ID-zero singleton forms can be overridden.) The former vector should be considered the owner of those pointers.

* File-save code needs to save forms contained in the "active-file ID-zero forms" list.

* We need to allow loading ID-zero forms, storing them in that vector, and warn upon encountering them, instead of erroring.

  * When loading an ID-zero singleton form, we need to search the "all ID-zero forms" list to see if one of them is of the singleton type; if so, we need to reuse that form-stub. This is essentially the same thing we do for non-ID-zero singleton form stubs; we just need to branch on where we search.

* We need to disallow overriding ID-zero forms unless they are singleton forms.

DovahKit will need to special-case form ID zero: we don't want lookups by ID to find these forms, and we need to allow multiple forms to share ID zero.

There are a few cases that I make no attempt to handle:

* I have no idea how a Camera Path or Idle being ID-zero will affect the logic for loading or saving those trees. I make no attempt to preserve ordering with respect to ID-zero forms.
