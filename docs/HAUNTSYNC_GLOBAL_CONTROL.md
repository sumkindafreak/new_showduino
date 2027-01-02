# HauntSync Global Device Manager — development contract v1

Status: priority development, not release-ready. Paired branch: showduino.com/hauntsync/global-device-manager.

## Architecture
The Comms S3 opens outbound certificate-verified TLS connections to HauntSync. It never accepts arbitrary cloud UART text. P4 owns all show state, timing and safety; Director and physical emergency inputs retain local authority. Offline operation is mandatory. The cloud must not activate, clear, confirm, cancel or reset an emergency, directly or through aliases. Browser emergency status is read-only. Normal show stop is separate. No configuration option may enable browser emergency commands.

## Delivery gates
1. Remove browser emergency controls and reject commands at Comms and P4; regenerate embedded assets, test aliases, direct API and timeline/deployment bypasses. Audit other browser surfaces and STOP:ALL semantics.
2. Account-owned system identity; single-use high-entropy physical pairing proof; revocable per-device credentials (never Supabase service-role keys); owner/operator/designer/technician access and isolation.
3. Read-only heartbeats with protocol version, Comms firmware, observed P4/Director connectivity and server receipt time. Unknown or stale is not clear/ready. Never transmit Wi-Fi credentials or hardware secrets. Node telemetry comes from P4.
4. Verified show staging using existing deployment protocol, content hash, P4 acknowledgement; never auto-start.
5. Remote operation only after explicit locally granted, expiring permission; exact action allowlist (start/pause/resume/normal stop), unique request ID, expiration, no replay, P4 validation and acknowledgement. No emergency commands or arbitrary raw commands. Local operator can revoke immediately. No queued commands after reconnect.
6. Bench qualification: router channel 1 versus other channels, link loss, reboot, TLS failure, OTA contention, emergency activation/clear from physical/Director, two or more runs, and permission isolation.

## Current blockers
Existing network code uses setInsecure for a legacy update/probe path. Never reuse this for cloud credentials. Shared ESP-NOW/STA radio channel compatibility must be verified. Existing local deploy endpoints can be reused only after authorisation and integrity review. Source edits alone are not a flash-ready safety fix until generated WebUI assets and firmware are rebuilt and tested.
