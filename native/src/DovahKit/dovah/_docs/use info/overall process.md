
# Use info - overall process

We load data in the following basic steps:

* Index all data files, creating `form_stub` instances for each form.

* Loop over all form stubs and build outbound use info.

* Deal with dangling uses.

* Make all use info bidirectional.

The process described [here](./building%20use%20info%20for%20a%20form%20type.md) only builds outbound form-to-form use info; that is: when run for any given user-form, it updates `form_stub::outbound` to store a list of all used-forms, along with the number of times each used-form is used, and any relevant [use info entry flags](./entry%20flags.md). This process is carried out across multiple worker threads.

If a form uses a non-existent form ID, then this is a *dangling use*. Information on dangling uses is stored as state on each worker thread.

Once this multi-threaded step has finished, all remaining work is single-threaded. First, we loop over each worker, examine each dangling use, and create "none-stubs" which represent the targets of dangling uses. (None-stubs exist so that we can ensure that a newly-created form doesn't accidentally end up with a form ID that is the target of a dangling use.) When we create a none-stub, we also add an outbound use to the user-form that had the dangling use.

Then, finally, we loop over all forms and make uses bidirectional: for each outbound use in a user-form, we create a matching inbound use in the used-form.

## Why do it this way?

For Skyrim.esm alone, we have to skim over 900,000 forms' serialized data to put together use info. For the best possible performance, we need multi-threading, but we can only safely multi-thread the process of building outbound uses. (If we multi-thread the process of building bidirectional uses, then every `form_stub` needs a lock, and we'll be hitting locks so often that we'll barely get any benefit from multi-threading.)

We store information about dangling uses on the worker threads. This is for two reasons:

* We used to store use info, on each form stub, as a map of form IDs to `use_info::entry` structs, with the other-side form pointer stored in the `entry`. This meant that we could build dangling uses in exactly the same way as all other uses. However, if we index use info by form ID, then it becomes impossible to properly track use info in cases where two user-forms have the same form ID and refer to a used-form. If we want to be able to handle those cases, then we *have* to store use info as a map of other-side form pointers to `use_info::entry` structs, with the latter holding only the entry flags and use count.
  
  When would two forms have the same form ID? [ID-zero forms](./id-zero%20forms.md) don't have form ID conflicts, and therefore multiple forms can use form ID zero at the same time.

* If we created none-stubs on demand, then that would mean that any worker thread can create a new `form_stub` at any time. Therefore all form ID lookups would have to hit a thread lock, which would ruin our multi-threading.

* Similarly, storing information about dangling uses on any shared struct (be it `file_load_order` or some overarching "process" struct that represents the full task of building use info) would require thread-locks.

It's easiest to just store that data on the "worker thread" objects themselves, and have `file_load_order` see to that data when we return to execution on a single thread.
