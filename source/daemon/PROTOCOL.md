# Strappy local service protocol v8

The daemon runs the C Responses runtime, scans, study, catalog refresh and
shared mutations. GUI clients read history, run state and catalogs from SQLite.
This is the step 4 protocol; prompt semantics from step 3 are retained.

## Endpoint and trust

The daemon takes absolute log, database, and resource-directory arguments and creates
`service.sock` beside that log. Endpoints are:

- Mac: `~/Library/Logs/Strappy/service.sock` (expand the home directory first).
- Rootful iOS: `/var/log/strappy/service.sock`.
- Rootless iOS: `/var/jb/var/log/strappy/service.sock`.

The containing directory must already be owned by the daemon's effective user,
mode 0700, and not a symlink. Sockets are 0600. Both sides authenticate peer
credentials against the intended UID (`getpeereid` on Apple, `SO_PEERCRED` on
Linux); the shipped probe expects its own effective UID. iOS clients must run
as mobile, not root. Unsandboxed processes with the same UID remain trusted.
A 0600 `service.lock` serializes servers and permits recovery of stale sockets
only by the lock owner. Regular-file/symlink collisions fail closed. The lock
file is retained across shutdown; unlinking a live lock would break exclusion.

The C `XPFoundation/strappy_ipc_platform` compatibility module isolates OS-specific credential, monotonic-clock, and
SIGPIPE-safe send APIs. The transport uses only system C libraries; execution commands additionally use
the shared C runtime and transient cJSON serialization. Server sockets, wake descriptors, and locks are close-on-exec.

## Framing

Every integer is explicitly serialized, unsigned, most-significant byte first.
No C layouts, pointers, native `long`, or native byte order are transmitted.
A frame is a 24-byte header followed by exactly `length` payload bytes:

| Offset | Width | Field |
| --- | --- | --- |
| 0 | 4 | ASCII `STPY` |
| 4 | 2 | Protocol version, currently 8 |
| 6 | 2 | Kind: request 1, reply 2, event 3 |
| 8 | 4 | Operation |
| 12 | 4 | Request ID; zero only for unsolicited events |
| 16 | 4 | Payload length, operation-specific maximum (below) |
| 20 | 4 | Status, zero in requests and events |

Protocol v6 separates prompt capacity from control-message capacity. All replies,
all events, and requests other than operations 16 and 28 remain limited to
4,096 bytes. Operation 16 permits 72 + 1,048,576 bytes; operation 28 permits
76 + 4,096 + 1,048,576 bytes. The daemon also checks the prompt and settings
lengths independently. These limits are fixed by v6; the snapshot's offset-28
field continues to advertise the small control/reply/event limit.

Clients use heap-backed submission buffers. After validating a negotiated
request header and its operation-specific limit, the server allocates only that
peer's large payload, incrementally fills it, and dispatches only a complete
frame. The buffer lives through command completion and is freed on completion,
disconnect, timeout, or shutdown. Incomplete transfers never persist options or
accept a run. At most 16 peers each retain one bounded incoming frame. The
blocking client send has one deadline across header and body (10 seconds for
large submissions); it handles partial writes without a chunk-upload protocol.

A connection starts with `hello`. Clients use nonzero strictly increasing
request IDs per connection, including failed requests. A repeated or lower ID
returns `duplicate_request` and is never executed, even if its payload differs.
Reconnect before exhausting the 32-bit counter. Replies echo operation and ID.
Transport request IDs are connection-local. Submission retry identities are
separate 256-bit keys persisted with the work before acceptance, as below.

Malformed magic/kind/oversized frames cause immediate disconnect. Unsupported
header versions receive a v7 incompatible-version reply then disconnect. Invalid
request kind, nonzero request status, or zero request ID similarly produce an
invalid-request reply then disconnect. The server handles partial reads/writes
and multiple frames on one stream. Each client has one bounded input frame and
an 8192-byte output queue, with at most 16 simultaneous clients. Extra clients
are closed; clients should back off before reconnecting. An overflowing output
queue disconnects that client instead of silently losing events. Incomplete
handshakes/frames or blocked output with no I/O progress time out after 30 seconds.
Idle subscribed clients do not expire. Each event-loop pass performs bounded
work per client; execution never occurs on this thread.

## Control operations and snapshot

| Operation | Name | Request payload | Success reply |
| --- | --- | --- | --- |
| 1 | hello | u32 minimum version, u32 maximum version | Snapshot |
| 2 | snapshot | Empty | Snapshot |
| 3 | subscribe | Empty | Snapshot, with subscription already active |
| 4 | unsubscribe | Empty | Snapshot, with subscription disabled |

The version interval must contain 6. `hello` is accepted once per connection.
Operations 2–4 are repeatable with new IDs. Every successful control reply is
exactly 36 bytes:

| Offset | Width | Field |
| --- | --- | --- |
| 0 | 16 | Opaque random service-instance identity from `/dev/urandom` |
| 16 | 8 | Instance-local committed-state revision |
| 24 | 4 | Readiness flags: bit 0 transport ready; bit 1 store ready; bit 2 execution ready |
| 28 | 4 | Maximum control/reply/event payload (4096) |
| 32 | 4 | Store reader ABI, currently 2 |

Production readiness is 7 after store/resource configuration and the execution
worker are ready. The transport fixture remains 1. Reader ABI 2 adds
`prompt_runs`; SQLite `user_version` remains 1. Old protocol versions fail closed.
The 36-byte snapshot is an identity/readiness/revision watermark. Read current
run state using the read-only run API after subscribing, just like history.

## Mutation command boundary

Operations 16 (submit prompt) and 17 (cancel run) use the binary payloads below.
Operations 28 (combined submission) and 29 (credential refresh) are described
below. Operations 18–27 are defined in the Step 4 command table at the end of this file.

Unknown operations return `unknown_operation`. Error replies use the numeric
status in the header and an un-NUL-terminated ASCII error code as payload:

| Status | Code |
| --- | --- |
| 1 | invalid_request |
| 2 | incompatible_version |
| 3 | handshake_required |
| 4 | duplicate_request |
| 5 | execution_not_ready |
| 6 | unknown_operation |

Logs and errors never include request payloads or credentials.

## Prompt and cancellation payloads

`submit_prompt` (16): u64 positive session ID, exactly 64 lowercase ASCII hex
characters representing a random 256-bit client retry key, then 1–1,048,576 bytes of
valid UTF-8 prompt text (no NUL). The session and account/model must already be
configured through the metadata commands below. The UI persists a pending
submission before sending and retries the same key after an uncertain reply or
reconnect. It does not create conversation rows itself.

Success is u64 run ID followed by u32 state: accepted=1, running=2, completed=3,
failed=4, cancelled=5, interrupted=6. A transaction stores the key, session and
prompt before this reply. Identical retries return the original run and current
state, including after restart. Reusing a key with different input returns
`request_conflict` (8). There is no automatic replay of interrupted work.

One run may be accepted/running per session, with up to 32 ordinary session
workers and a separate maintenance worker. Another submission for an active
session returns `service_busy` (7). Each peer reuses one command worker; up to
16 peers can be connected. Commands on a control connection execute FIFO.
Storage waits and provider/tool work never block socket servicing.

`submit_with_options` (28): u64 session ID, 64-byte retry key, u32 settings-byte
length, that many bytes of a string-valued JSON `options` command, followed by
nonempty UTF-8 prompt text. The settings length may be zero and must not exceed 4,096 bytes. Prompt text
has its own 1,048,576-byte limit, independent of the settings size. Settings must target the same session. Validation and
settings/run writes precede acknowledgement; the writes commit atomically.
Reply/state and prompt/session retry-key conflict semantics match operation 16.
On a retry of an accepted key, captured settings are not reapplied, even if the
retry's settings differ. The original committed run remains authoritative.

`refresh_credentials` (29) is retired and returns invalid. Refresh now uses
operation 30 credential jobs, like other potentially blocking account operations.

`cancel_run` (17): u64 session ID followed by u64 run ID. The run must be the
session's latest run, protecting a newer prompt from a stale cancel. Success has
the same 12-byte run/state reply and confirms the cancellation request was
persisted; it does not promise execution has already stopped. Repeated cancels
and cancellation of an already terminal latest run succeed without replay.
Cancellation polls cover HTTP, retry waits, OAuth refresh and tools/Bash.

Error frames contain a numeric status and a stable ASCII identifier. In addition
to the transport errors, `storage_error` (9) means acceptance/state persistence
failed. Prompt commands carry no credentials or provider response payloads. Step 4
authentication commands carry credentials only to the daemon over the private,
authenticated socket; they are never logged or persisted in SQLite. A lost
connection never cancels work.

## Events, workers, and reconnect

Event IDs 32–35 mean session, ledger, catalog, and run-state changed, respectively.
Request ID/status are zero. A global invalidation contains the 36-byte snapshot.
A scoped invalidation contains that snapshot plus two big-endian u64 fields:

| Offset | Width | Field |
| --- | --- | --- |
| 36 | 8 | Positive affected session ID |
| 44 | 8 | Model-request ID for ledger changes; zero when row detail is unavailable |

IDs must fit positive signed 64-bit integers. A scoped ledger event invalidates
the affected request and its suffix: later cumulative cost/time totals can depend
on earlier requests. Isolated study batches identify the first request in their
prompt group because completion changes context inclusion for the entire group.
Run-only events update status without reading history.
No events are emitted for rejected commands or heartbeat ticks.

`strappy_ipc_server_committed_scope` is the worker-to-event-loop boundary, called
only after the transaction commits. It increments the revision under a mutex,
deduplicates up to 64 topic/session/request hints, and wakes the loop through a
nonblocking pipe. Overflow explicitly widens retained hints to global topic bits;
a full wake pipe cannot lose those hints. `strappy_ipc_server_committed` publishes
an unscoped hint for global changes. A subscribed peer executing a command retains
topic bits and receives global recovery hints after its reply. Slow subscribers
are disconnected rather than silently losing events. Workers own database/provider
work; the loop owns client descriptors. Stop and join workers before destroying
the server. The offline fixture simulates commits without an application database.

Connect, authenticate, send `hello`, then send `subscribe`. Subscription and its
snapshot watermark are established in one event-loop operation, so a concurrent
commit is covered by the returned snapshot or a subsequent event. Replies and
events share one ordered stream; dispatch by kind and correlate replies by ID.
Events already queued before `unsubscribe` can arrive before its reply.

Notifications are refresh hints. On first subscription, reconnect, changed
instance identity, or lost change detail, refresh **all** affected state from its
authoritative read layer. An event can represent coalesced changes; never
interpret it as an ordered transaction log. Events for different topics may
share a revision. Only discard events at/below a watermark after refreshing all
state through that watermark; do not discard a second topic just because the
first topic carried the same revision. GUI clients open read-only connections only while their service monitor has
negotiated store readiness and the matching ABI. Disconnect revokes readiness;
reconnect causes a full committed-state refresh. Ordinary events preserve their
topic and session scopes, coalesce on the main loop, and refresh only affected views. Session
option changes do not invalidate the ledger or reload conversation HTML. Unsent
UI option drafts survive refreshes. The monitor uses a background
thread with bounded I/O and one-second retry delay, never socket I/O on the UI
thread. Retained paginated readers hold private temporary-table snapshots, not
live WAL read transactions. See [STORAGE.md](STORAGE.md).

Do not cancel accepted work when a client disconnects. The client API is
synchronous and has bounded monotonic deadlines. Short control operations run
on the GUI main thread; prompt/authentication work uses separate threads.
After any I/O/protocol error, close it and resynchronize on a fresh connection.
The current store monitor handles control-request correlation, reconnection
backoff, and UI refresh hints. The `StrappySession` adapter sends prompts and cancels on background threads.
The monitor keeps a bounded 256-entry process-local change journal. Each WebView
owns its own cursor, advanced only after a successful refresh for its current
session/document generation. First use, reconnect, journal overflow, more than
64 dirty requests, or missing ledger detail requests a full snapshot. Otherwise
the reader reconstructs message content only from the earliest dirty request
forward, including deletions and late tool outputs behind the append cursor.
The renderer replaces only changed DOM rows and removes absent rows in that
range. Earlier content and unchanged disclosures remain intact. Prefix numeric
aggregation for cumulative totals still visits earlier requests; older edits
may require a longer suffix. No schema change or persistent revision log is used.
 `FileScanner` sends commands
and reads catalog snapshots; it no longer performs scanning in the UI.
Short metadata/acceptance commands and their completions run inline on the GUI
main thread, including the socket send/receive. A permanent caller-owned control
connection preserves their FIFO order. Background callers have independent
connections and cannot hold a client-side control lock. Credential operations
use daemon jobs with background status polling. No metadata command is automatically
retried after a lost reply. See [ASYNC_UI.md](ASYNC_UI.md) for completion and
app-wide asynchronous error delivery.

## Validation

`make -C source/daemon/tests daemon-test` exercises the actual daemon plus a worker
fixture. The complete offline suite includes it. Native, provider-free smoke
checks use the same portable C client:

```sh
strappyd --ipc-probe /absolute/private/directory/service.sock
```

See `VALIDATION.md` for observed platforms and limitations. The probe does not
connect to providers or access application data.

## Step 4 command payloads (IPC v8, reader ABI 2)

Operations 18–25 and 27 accept bounded UTF-8 JSON objects with string values only.
JSON is transient wire serialization, never a database document. Integer fields
are decimal strings, preserving 64-bit identifiers on PPC/32-bit clients and
avoiding floating-point rounding. Duplicate keys, non-string values, embedded
NUL, invalid UTF-8 and trailing input are rejected. The control frame limit remains 4096
bytes, including all keys and credential text. Replies contain an identifier as
UTF-8 text for creation, the refreshed account identity for OAuth refresh, or an
empty success body. Other failures use the existing structured status codes.

| Operation | Payload |
| --- | --- |
| 18 set session options | `action=options`, fields below |
| 19 create session | `action=create_session`, `directory` |
| 20 delete session | `action=delete_session`, `session` |
| 21 approve model | `action=approve_model`, `id`, `value` (0/1) |
| 22 approve database | `action=approve_database`, numeric `id`, `value` (0/1) |
| 23 start scan | `path` (absolute), `quick` (0/1) |
| 24 start study | `directory`, `key` (64 lowercase hexadecimal characters) |
| 25 mutate | One of the actions below |
| 26 work status | Empty request; reply is three network-order u32 values: active operation, last worker operation, terminal run-state enum (0 means none) |
| 27 refresh catalog | `id` (provider account ID) |

Operation 25 actions:

- `options` / `defaults`: `session` (options only), `mask`, `model`, `account`,
  `assistant`, `directory`, `fallback` (defaults), `rounds`, `web_provider`,
  `web`, `bash`, `one_tool`, `quality`. Flags are 0/1; mask is the existing
  `strappy_session_option_mask`. The Cocoa adapter sends the complete options
  record; only selected fields change.
- `create_session`, `delete_session`, `approve_model`, `approve_database`: same
  payload as their dedicated operation IDs.
- `default_model`: `id`; `hide_database`: numeric `id`, `value` (0/1).
- `create_account`: provider `id`, `name`; `update_account`: account `id`, `name`,
  `endpoint`, `output`, optional `token`; `archive_account`: account `id`.
- `create_model` / `update_model`: provider `id`, `wire`, `name`, `context`,
  `output`, `reasoning`, `image`, `functions`, `price_input`, `price_output`,
  `price_read`, `price_write`. `archive_model`: provider `id`, `wire`.
- `delete_study`: assistant database `id`; `reset_study`: no other fields.
- `include_context`: `session`, model request `id`, `value` (0/1).
- Credential actions (`update_account`, `archive_account`, `refresh_oauth`,
  `delete_oauth`) require operation 30 jobs; they are rejected on the ordinary
  mutation operation.
  `save_oauth`, `save_official`, and `official_registration` are internal service
  operations and are rejected over IPC.

Only prompt submission is automatically retried by the client. A lost mutation
acknowledgment requires reading committed state before an explicit retry.

## Authentication and credential jobs (v7)

Operation `auth` (30) uses bounded string-valued command objects on independent
connection workers, outside the metadata control lock. Version 7 requires a
matching app/service pair; reader ABI 2 and SQLite `user_version` 1 are unchanged.

- `auth_start`: active ChatGPT account `id` and 64-character lowercase hexadecimal
  `key`. Starts legacy device authorization or official browser authorization
  according to the selected account's provider; a retained key resolves to the same job,
  and another account using that key conflicts. A new login is refused while
  that account has unfinished jobs.
- `credential_start`: active account `id`, opaque `key`, `credential_action`,
  and the action's fields. Actions are `credential_status`, `update_account`,
  `refresh_oauth`, `delete_oauth`, `archive_account`, and official-account
  `refresh_models`. Account updates use the
  existing `name`, `endpoint`, `output`, optional `token` fields; refresh uses
  expected `identity`. Other actions require only the account. Reusing a retained
  credential-start key returns conflict; clients submit once and only poll.
- `auth_status`: account `id` and `key`. A missing key returns `state: unknown`.
  It must never be interpreted as permission to replay a mutation.
- `auth_callback`: official account `id`, pending authorization `key`, and
  `callback`, the complete returned loopback callback URL (at most 3500 bytes,
  additionally bounded by the 4096-byte encoded control-command limit).
  Only an awaiting official authorization accepts it. It is transient and
  state/redirect/registration-validated by the daemon, never stored in SQLite.
- `auth_cancel`: cancels a device or browser authorization job. Credential mutations cannot
  be cancelled after acceptance; status is returned without changing their work.

Snapshots contain `state`, public `url`, `code`, `identity`, and `result` strings.
Login states are `requesting_code`, `awaiting_user`, `signed_in`, `failed`, and
`cancelled`. Credential states are `queued`, `running`, `completed`, and `failed`.
On completion, `result` is empty for mutations, a display identity for refresh,
or a JSON-encoded public object (`present`, `identity`, `needs_refresh`) for
credential status. Official status additionally reports `plan_disabled` when
validated sign-in lacks direct-plan permission. A saved sign-in can therefore
coexist with an authorization job's explanatory `failed` result. Official browser
jobs have an empty `code` and a transient authorization `url`; they never include
an ID-token hint. Status never contains access, refresh, ID, bearer or device tokens.
No secrets or raw job payloads are persisted to SQLite.

Acceptance returns before Keychain/network work. Clients query status after an
uncertain acceptance reply without resending the action. At most 64 jobs are
retained; completed slots are evicted oldest-first. Restart forgets all jobs.
Unknown outcomes require checking current stored state before an explicit retry.

Credential jobs run FIFO per account. Login commit and credential jobs share an
account lock; global authentication/control locks never span Keychain or network
work. Sign-out/archival acceptance cancels pending login. A save already in
progress finishes before the queued deletion; a cancelled login waiting to save
cannot restore credentials afterward. Prompt refresh retains the same underlying
Keychain account lock. Shutdown cancels authorization, wakes queued jobs, and
joins all workers before releasing their shared state.

## Keyed scan and catalog completion

Scan (23) and catalog refresh (27) accept an optional `key` string containing
64 lowercase hexadecimal characters. The Cocoa UI always supplies a fresh
random key. Accepted keyed jobs retain running (2), completed (3), failed (4),
or interrupted (6) state in a process-local ring of 64 outcomes. Reusing a
retained key returns conflict (8), without executing the operation again.
Unkeyed diagnostic clients retain their existing behavior.

Work status (26) keeps its existing empty-request / 12-byte activity snapshot.
A 64-byte lowercase hexadecimal request instead looks up exactly that key and
returns one network-order u32 state. Zero means unknown: never accepted, evicted,
or lost across daemon restart. This additive query does not change SQLite or
its schema version. An older service rejecting the query is likewise treated
as an unknown outcome by the client, never as successful completion.

Cocoa waits for keyed completion off the main thread using read-only queries.
It reports the result once on the main thread even if the daemon finishes
before the first poll or all running hints coalesce. Ordinary submission is
still sent once; neither a lost acknowledgment nor a missing result permits
automatic replay. The activity monitor continues to reflect other clients'
work, but cannot complete a locally tracked job from its aggregate snapshot.
