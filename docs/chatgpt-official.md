# Official ChatGPT integration

Implementation reference: OpenAI's OSS token-sharing documentation reviewed on
2026-11-07. This is a separate provider, not a conversion of Codex credentials.
Live OpenAI consent, production inference, and native iPhone behavior have not
been verified. Cross-builds and local synthetic servers do not prove those paths.

## Opt-in setup and rollback

1. Keep the existing **ChatGPT — Legacy** account. Its provider ID, Keychain
   namespace, catalog, conversation associations, and experimental kill switch
   are unchanged.
2. Add **ChatGPT — Official** in Accounts, then choose **Continue with ChatGPT**.
   This requires new consent; legacy tokens are never copied or relabeled.
3. Open the authorization link in a modern browser. On the same Mac, the daemon's
   loopback listener can finish the callback automatically. For another device,
   copy the authorization link there, approve it, then copy the browser's entire
   final `http://127.0.0.1:<port>/auth/callback?...` URL back to Strappy. A failed
   localhost page on the browser's device is expected in this cross-device case.
   On iOS use **Submit copied callback URL**; on Mac paste into the callback field
   and submit it. The pending attempt must still exist on the original device.
4. After sign-in, models are fetched using that account's token. **Refresh Models**
   retries discovery without signing in again. Only `visibility: list` entries
   are offered for that account, in server order. Existing whitelist choices are
   preserved. Enable desired models in model preferences, then explicitly choose
   the account/model in Session Defaults or a new conversation.
5. **Manage usage** opens ChatGPT Settings → Usage. Eligible requests use the
   ChatGPT plan's allowance or permitted credits; this is not unlimited usage or
   API-key billing. A valid sign-in without direct-plan consent is retained but
   cannot send inference. Continue with ChatGPT again to enable permission.

No login changes the selected default or rewrites existing conversations. A new
conversation is the simplest migration path. Selecting the retained legacy
account/model in the updated app is the supported rollback. Downgrading binaries
against the extended database is not validated; back up data before deployment.
No quota, permission, or network error silently switches accounts or billing.

## Ownership and security

- `strappyd` owns OAuth, HTTPS, ID-token validation, Keychain access, refresh,
  revocation, model discovery, and Responses transport. Apps display job state
  and submit commands. No access, refresh, or ID token is returned through IPC.
- Official provider ID: `openai_chatgpt_official`. Keychain service:
  `com.altivecintelligence.Strappy.openai-chatgpt-official`, credential kind
  `chatgpt_direct_v1`. A separate `host.v1` record retains the generated UUIDv4
  host URI. Existing `StrappyKeychain` → `XPKeychain` → `AIKeychainStore` mechanics
  are reused; this is not a second Keychain implementation.
- First authorization uses `dynamic_agent_client` and Strappy's actual name.
  The issued client ID, verified subject, and installation host ID are retained
  for returning authorization, including after successful sign-out. Each account
  registration has its own credentials, even when email addresses match.
- Each attempt gets fresh random state, nonce, and S256 PKCE. The listener binds
  only IPv4 loopback on an available ephemeral port. Manual callbacks must match
  the exact redirect URL, state, and expected client registration. Duplicate
  query/JSON fields are rejected. Attempts expire after fifteen minutes; cancel
  or restart discards their verifier and callback code.
- An ID token is checked against the pinned OpenAI issuer, fetched JWKS, RS256
  signature, audience/authorized party, expiry/not-before, nonce, and retained
  subject before credentials can replace a saved connection. Device clock errors
  fail closed. Stored token bytes and OAuth response bodies are not logged.
- Intentionally omit `id_token_hint` from authorization URLs sent to the UI or
  clipboard. This protects the daemon-only token boundary, at the cost of a
  possible extra browser account-selection step. Returning authorization still
  reuses the issued client ID, and validates the new identity.
- Production requests require TLS verification and the bundled CA file; HTTP is
  accepted only by separately compiled loopback fixtures. Auth redirects are not
  followed. Endpoint overrides are not available for official accounts.
- Refreshes are serialized by the existing per-account credential lock. Rotated
  tokens are persisted even if UI cancellation occurs. Temporary failures retain
  credentials; terminal refresh-token errors clear tokens, not registration.
  Numeric `earliest_refresh_at` timestamps are honored. An unknown representation
  conservatively defers proactive renewal until access-token expiry.
- Sign-out attempts server revocation before clearing local tokens. If revocation
  fails, sign-out fails and credentials remain for retry; disconnect the app in
  ChatGPT Settings if necessary. Successful sign-out clears access, refresh, and
  ID tokens while retaining registration. An archived account preserves history.
- Authorization and callback URLs are sensitive transient values. Do not put
  them in logs, screenshots, bug reports, or persistent UI state. Their short-lived
  authorization code is not an access token, but still must be protected.

## Storage and inference

The owner-approved upgrade extends the provider CHECK constraints by rebuilding
`provider_accounts` and `models` transactionally, preserving their rows, columns,
indexes, triggers, and identities. Foreign keys are checked before commit.
`user_version` stays 1. `official_account_models(account_id, model_id, ordinal)`
normalizes account-specific availability; retired model rows remain for history.
A failed model import rolls back instead of replacing a working catalog. Route
validation, defaults, and session model selection enforce account membership.

The official request profile uses public `/v1/responses`, Bearer authorization,
`stream: true`, and `store: false`. It sends the full input history, converts any
old system-role input to developer role, and adds the local tool namespace when
replaying function calls. Local functions live in the `strappy` namespace;
hosted web search remains a top-level tool. Model/account policy can still reject
an optional capability. Unsupported output-token limits, metadata, temperature,
HTTP previous-response IDs, and prompt-cache retention are not sent. Codex and
OpenRouter transport behavior remain separate.

A completed official SSE response is required; the legacy `response.done` alias
is not accepted as official completion. Admission `detail` bodies, structured
quota errors, incomplete responses, and mid-stream errors are failures, not
successful empty answers. Quota errors do not assume a reset time or an exhausted
entire subscription. Official inference is not automatically replayed once an
SSE event has arrived; pre-stream temporary errors retain bounded retry behavior.

## Validation and remaining acceptance

Native synthetic probes passed on 2026-11-07 on both x4-vm (Mac OS X 10.4.11,
PowerPC) and x9-vm (Mac OS X 10.9.5, x86_64): official sign-in/refresh,
provider/catalog upgrade, and existing authorization-manager regressions.
The first Tiger run found a Leopard-only `fcntl$UNIX2003` dependency introduced
by a POSIX feature macro; removing that macro restored the Tiger ABI, and all
three probes then passed. User Keychains and installed app data were untouched.

Portable checks, always offline:

```sh
make -C source/daemon/tests clean test
```

The added `official-signin-test`, `official-catalog-test`, and
`official-responses-test` exercise synthetic signed identities, actual loopback
callbacks and manual return, PKCE/state/nonce, invalid claims, registration reuse,
missing direct scope, refresh rotation/timing/error recovery, migration rollback,
legacy history/default preservation, account-specific catalogs, request shape,
namespace replay, admission/quota/incomplete failures, and legacy isolation.
The adapter harness also verifies official HTTP headers and SSE completion policy.
Auth-manager regression tests cover cancellation/FIFO/sign-out using fake stores.
None of these tests read the user's real Keychain or send a production request.

Build offline native probes inside Altivec:

```sh
make -C source/daemon/tests -f native.mk PLATFORM=macOS \
  TEST_PRODUCTS='official-signin-probe official-catalog-probe auth-probe' debug
```

Stage those executable products in a fresh directory below `~/Desktop` on each
Mac. Run `official-signin-probe`, `official-catalog-probe "$PWD/fixture.sqlite"`,
and `auth-probe`, recording each exit status and log. The catalog probe requires
an unused database path. Do not point a probe at installed app data. The native
probes test C auth/storage behavior, not the AppKit UI or real Keychain consent.

Before calling this production-verified, still perform explicit live consent,
model discovery, one bounded inference/tool round, refresh/reconnect, and remote
revocation with an eligible test account. Native iOS browser backgrounding,
clipboard return, Keychain behavior, and UI layout need a real supported phone.
Tiger/PPC and Mavericks/x86_64 synthetic successes do not establish iOS 5 support.
Live requests require separate authorization; the default suite must remain
unconditionally offline.
