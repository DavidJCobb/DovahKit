
# Renumbering forms

The act of "renumbering forms" refers to any instance where a form ID is changed.

## As an internal bookkeeping operation

When you save a file with its "light" flag changed, that file's load order prefix will change, and thus we need to mass-renumber all (non-injected) forms defined by this file so that their in-memory form IDs match the new load order prefix.


## As an editing operation

Forms other than singleton forms can be renumbered under the following circumstances:

* The form is defined within the active file (even if injected).

* The desired form ID is valid (i.e. not out-of-bounds; not zero[^cannot-become-id-zero]).

* The desired form ID is not within the hardcoded ID range, *or* the active file is an ESL file and is allowed to co-opt the hardcoded ID range.

* The desired form ID is not occupied by another form stub.

[^cannot-become-id-zero]: We cannot allow renumbering a form to ID zero even if the form is defined in the active file, because if other forms are using the to-be-renumbered form, then we'll end up with a case of forms using an ID-zero form, which is illegal (i.e. non-serializable). We have a "sever all references to" function, but this was only ever designed for severing uses of a to-be-deleted form, and some loaded form types have to quietly refuse to sever uses in some specific cases.


### Renumbering singleton forms

Singleton forms would be legal to renumber under the following cases, but this is not implemented in DovahKit:

* The desired form ID is valid.

* One of these is true:

  * The singleton form is of a type that has a default hardcoded form ID, and the desired ID is that hardcoded form ID.

  * The desired form ID is not within the hardcoded ID range. 
  
  * The active file is an ESL file and is allowed to co-opt the hardcoded ID range.

* The desired form ID is not occupied by another form stub, unless it is one of the form stubs that represents form IDs that this singleton form has ever occupied.

Unfortunately, I still need to figure out how to handle the logistics of renumbering a singleton form. In particular, I need to know how to deal with the case of an active file which erroneously supplies multiple records for the same singleton form, potentially with different form IDs.

The basic process would be this:

* Check if the destination form ID is already occupied by a form stub that represents a form ID that this singleton form has ever occupied.

  * If so, then make that stub the new canonical stub.

  * Else, create a new form stub with the destination form ID, and make it the new canonical stub.

* Check if the singleton form was only ever placed in the source form ID by the active file. 

  * If so, delete the stub we're renumbering.

  * Else, remove the active file from that stub's source file list.

However, that doesn't work, because code that wants to renumber a stub won't expect that stub to be flat-out deleted by the renumbering operation. So instead, we have to do this:

* Let the ID we're renumbering from be the *source ID*, and let the ID we're renumbering to be the *destination ID.*

* Let the to-be-renumbered singleton stub be the *subject stub*.

* Check if the destination form ID is already occupied by a form stub (hereafter: the *occupier stub*) that represents a form ID that this singleton form has ever occupied.

  * If so:

    * Sever all uses of the occupier stub.

    * Delete the occupier stub.

  * Renumber the subject stub to use the destination ID.
    
  * Check if the singleton form was only ever occupied by the singleton form as a result of records defined in the active file. If not, then create a new stub whose form ID is the source ID, and set its source file list to match all records up to and including the last record that placed the singleton form in that form ID.

We face two problems here:

* The "sever all uses of form" function, on loaded form data, was only designed for the specific case of deleting forms (either deleting active-file forms from memory, or flagging non-active-file forms as "deleted"). Some loaded form types quietly disobey this function when the to-be-deleted form isn't defined in the active file, due to those form types' own internal needs (with respect to uses of forms that are merely flagged as "deleted"). Therefore if we use this form data API, as it currently exists, we risk leaving a dangling pointer (if one of these form types erroneously had a use of a singleton form).

* The terminal step requires that we be able to tell which source files are responsible for a singleton form occupying a given form ID. We do not retain this information post-load. The only way to recover it would be to loop over the source file list for a singleton stub, open a view to each record, and check what form ID that record ID resolves to.

(There's actually a third problem, too: use info, for uses of singleton forms by other forms, would be mangled by this step. But then, it's mangled anyway: if any form erroneously contains a use of a singleton form, it will end up using the form stub for the specific form ID at issue, rather than using the singleton form's canonical stub. In essence, we can't tell the difference between "I am using this singleton form via the form ID it had at this moment in time," and "I have a dangling use of a form ID that is currently unoccupied but was once occupied by a singleton form;" another way of conceptualizing this issue is that we can't properly resolve the former to (what is as of the end of the load process) the canonical stub, nor identify the latter as a dangling use.)