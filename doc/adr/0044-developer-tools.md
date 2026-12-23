# 0044 — A window for developers that talks to databases and services

- **Status:** Proposed (asked for by the maintainer, 2026-12-23)
- **Date:** 2026-12-23
- **Deciders:** the maintainer

## Context

The maintainer asked for a viewer for databases (SQL, NoSQL, Redis, ClickHouse, Kafka), monitors for Docker and Kubernetes, and a tool to send web requests. Each of these speaks its own protocol, and rule 7 of `AGENTS.md` wants few dependencies.

## Options

- **A. A client library for each server** (libpq, hiredis, mongo-cxx, librdkafka). Fast, and it can do everything, but five or more new dependencies in the resident process.
- **B. Qt's own parts, and the client programs for the rest.** Qt SQL has drivers for PostgreSQL, MySQL and SQLite. Redis and ClickHouse speak simple protocols over a socket and HTTP. MongoDB, Kafka, Docker and Kubernetes have programs that their users have, in the container if not on the computer.
- **C. Only programs.** `psql` and `mysql` write tables for people, which are hard to read back.

## Decision

Option B.

- The app links Qt SQL. The drivers for PostgreSQL and MySQL are optional packages; without them the page says which to install.
- `core/dev/` holds what can be tested without a server: the Redis protocol, tables, quoting of names, addresses, curl commands. `app/dev/` asks the servers.
- MongoDB is asked with `mongosh`, Kafka with its own tools, either installed or in a Docker container the user names. The container's name is checked, and arguments go in a list. One fixed shell script finds Kafka's tools, whose names differ; what the user typed reaches it as arguments only, so rule 3 holds.
- Each question has its own connection, which ends with the answer. Nothing is asked before the user chooses a connection. The Docker and Kubernetes pages read every five seconds while they are in sight.
- A new SQL connection only reads at first, enforced by the server. It guards against mistakes: a query can still turn it off.
- Passwords and tokens are in the desktop's keyring, under a name with the server in it. They are never in a log, in the arguments of a program, or in a copied curl command. MongoDB's goes to `mongosh` in its environment. Connections and requests are in files that only the user can read.
- Web requests keep no cookies. A request with any header or a sign-in follows a redirect only to the same server.

## Consequences

- Transactions over several queries do not work, and each question costs a new connection. Kafka's tools take a few seconds each.
- A query that was stopped in Daylayer goes on at a SQL server for up to a minute.
- A key typed as a header is saved with the request, in that private file and not in the keyring; only the sign-in fields go to the keyring.
- Kafka with a sign-in and MongoDB addresses with several servers are not supported.
