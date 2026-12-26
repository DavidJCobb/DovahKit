
# Singleton forms

There are two form types that are actually singletons: the Default Object Manager (DOBJ) and the NavMeshInfoMap (NAVI). The game will only create one instance of either form type; if the game loads multiple records with different form IDs, it'll feed those IDs into those same instances rather than creating new instances.

A side effect of that behavior is that singleton forms can be moved from one form ID to another, when they consume a record with a different form ID.

This has a few consequences:

* It is impossible for one form to reliably use a singleton form. To save such a use, a program would have to write the singleton form's ID into the user-form's record, which is to say: the user-form's record will contain whatever form ID the singleton form had *at the time.* If a later-loading file moves the singleton form to a different form ID, then that serialized form ID will end up being a dangling use.
  
  First, the game parses all records, creating all forms and loading their data. During this phase, serialized record IDs are written into what's basically a C `union` between a record ID and a pointer. Then, after all files have been parsed, the game will loop over all forms and call a virtual member function which resolves record IDs into form IDs, and then looks up those form IDs to get and store form pointers.

  Consider, then, the following scenario: File A places DOBJ at form ID 000000031; File B contains a FLST that uses DOBJ; and File C places DOBJ at form ID 02001234. Thus, File B's FormList will load form ID 00000031 into the FormList contents, and then after all forms are in memory, the game will look up that form ID and (presuming these are the only three files being loaded) find nothing, because DOBJ was later moved to 02001234.

* Singleton forms can inadvertently block record injections. Files in a load order are not required to be ordered contiguously with their masters: if File C's sole master is File A, the game is allowed to load some File B between them. If C attempts to inject a form into A, but File B injects DOBJ or NAVI into that same form ID, then C's record will be treated as a mistyped override and fail. (But then, this is the same hazard as with any record injection. The trick is that a later-loading File D can then move DOBJ out of that form ID, such that it's harder to know why the injection failed.)

From the perspective of other forms and Use Info, singleton forms are basically blipping in and out of existence in different places.

## DovahKit's handling

Previous versions of DovahKit potentially created multiple form stubs for a singleton form, in order to track all form IDs that were ever occupied by the singleton, and treat these form IDs as reserved from any other use. However, that behavior isn't game-accurate and, on reflection, isn't even fully sensible. It also creates significant difficulties with implementing editing operations for singleton forms, particularly renumbering them (which in turn is problematic for the case of ID-zero singleton forms).

We now create only a single form stub for a singleton form. If we load a record for the singleton form that has a different form ID, we move the stub to that form ID. We do keep "ledgers" of all form IDs that have ever been occupied by each singleton form, so if the user asks to renumber some form to some form ID, the frontend could decide to check whether that form ID has ever been occupied by a singleton form, and if so, warn the user.
