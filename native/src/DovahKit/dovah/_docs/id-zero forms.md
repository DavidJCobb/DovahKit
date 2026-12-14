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

* Form-stubs currently track use info using maps that are indexed by form ID.[^use-info-by-form-id] This needs to change to index the maps by form-stub pointers instead, so that a form being used by multiple ID-zero forms can tell those forms apart.

  * This is the harder change to make.

* `file_load_order` needs to store two `std::vector<form_stub*>`s: one for all ID-zero forms, and one for ID-zero forms created or overridden by the active file. (Remember: ID-zero singleton forms can be overridden.) The former vector should be considered the owner of those pointers.

* File-save code needs to save forms contained in the "active-file ID-zero forms" list.

* We need to allow loading ID-zero forms, storing them in that vector, and warn upon encountering them, instead of erroring.

  * When loading an ID-zero singleton form, we need to search the "all ID-zero forms" list to see if one of them is of the singleton type; if so, we need to reuse that form-stub. This is essentially the same thing we do for non-ID-zero singleton form stubs; we just need to branch on where we search.

* We need to disallow overriding ID-zero forms unless they are singleton forms.

* We need to disallow editing any form to use an ID-zero form.

  * The UI needs to hide ID-zero forms from any widgets that are used to set a form use (e.g. `DKFormPicker` as well as numerous bespoke UI models).
  
  * All setters in Dovahscript that can assign to a form-use need to raise a Lua error when assigning an ID-zero form to the form-use.
  
  * `form_reference_t` should probably `assert` that it's not being set to an ID-zero form.

DovahKit will need to special-case form ID zero: we don't want lookups by ID to find these forms, and we need to allow multiple forms to share ID zero.

[^use-info-by-form-id]: This is done so that we can handle dangling uses as easily as possible. We read use info on multiple threads; for any given form, we gather all outbound uses and create use info entries with the used form ID as the key. After outbound use info is built with multiple threads, the main thread loops over all forms to make that use info bidirectional, and to create placeholder "none-stubs" to serve as the used-forms for any dangling uses. Therefore we need to be able to store use info even when there is no used form-stub. We only need to store that during the use-info-build process, but the way it's currently implemented is to store all use info on the form stub, by form ID.
    
    The consequence this has for handling ID-zero forms is that the use info system can't distinguish between different ID-zero forms. If a form is used by multiple ID-zero forms, it can't properly track use info for all of them.

The use-info change will be the hardest to make. We need to do this:

* UIB worker threads need to store a `std::map<form_stub*, std::pair<bare_form_id_t, size_t>>` i.e. a map of dangling uses (key type is the user-form; value type is the used form ID and the use count).

* UIB interface must be constructed with a reference to a "context" object, which in turn must have a reference to the worker thread.

* `form_stub::build_outbound_refs` must be passed a reference to the "context" object, and use that to construct the UIB interface.

* UIB interface `commit` must do the form ID lookup (move it out of `form_stub::_add_outbound_reference`, and delete the form ID overload for that function).

  * For performance's sake, we want to skip the form ID lookup if we're amending an existing use-info entry on the form stub that already has the form pointer. This means accessing the `form_stub::outbound` map directly.

* If UIB `commit` form ID lookup fails, UIB must write the use into the worker thread's dangling-use map (accessed via the UIB context).

* `file_load_order::_build_none_stubs` must loop over each worker thread's dangling-use maps, lookup-or-create none-stubs for the used IDs, and create use info entries on both the user and used forms. It must then clear those maps (so we don't accidentally have that state bleed through unloading one set of files and loading a new set of files with the same `file_load_order`).

* Then, finally, we can restructure use info to treat other-side form-stub pointers as keys, rather than form IDs, and we can remove the `other` field from use info entries. This will force changes to all code that accesses use info, as well as changes to file-save code (forms that are discarded during save must have uses severed *before* the discard; use info keys will no longer need to be adjusted when forms are renumbered individually *or* en masse after converting to/from ESL; etc.).

I want to store dangling uses on the UIB worker threads so that I don't have to do thread-locking every time we commit outbound uses. If we create none-stubs on demand, then every form ID lookup in UIB `commit` has to lock, which means that building outbound uses in parallel will be less effective.

Those changes need to happen before the other work to support ID-zero forms.
