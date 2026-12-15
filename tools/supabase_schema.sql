-- Tetorisu Studio — Supabase schema for profiles + rudimentary ELO (W-79).
-- Run in the Supabase dashboard SQL editor (or via service_role key server-side).
-- Auth: Supabase Auth, email + password (enabled in Authentication → Providers).

create table if not exists public.profiles (
  id uuid primary key references auth.users (id) on delete cascade,
  username text not null unique check (char_length(username) between 3 and 16),
  elo int not null default 1000 check (elo >= 0),
  wins int not null default 0 check (wins >= 0),
  losses int not null default 0 check (losses >= 0),
  created_at timestamptz not null default now()
);

create table if not exists public.matches (
  id bigint generated always as identity primary key,
  a uuid not null references public.profiles (id),
  b uuid not null references public.profiles (id),
  winner uuid references public.profiles (id),
  a_elo int not null,
  b_elo int not null,
  played_at timestamptz not null default now()
);

create index if not exists matches_a_idx on public.matches (a);
create index if not exists matches_b_idx on public.matches (b);
create index if not exists profiles_elo_idx on public.profiles (elo desc);

alter table public.profiles enable row level security;
alter table public.matches enable row level security;

drop policy if exists "profiles read all" on public.profiles;
create policy "profiles read all" on public.profiles for select using (true);

drop policy if exists "profiles insert own" on public.profiles;
create policy "profiles insert own" on public.profiles for insert with check (auth.uid() = id);

drop policy if exists "profiles update own" on public.profiles;
create policy "profiles update authed (client-trusted elo, W-79)" on public.profiles for update using (auth.role() = 'authenticated');

drop policy if exists "matches read all" on public.matches;
create policy "matches read all" on public.matches for select using (true);

drop policy if exists "matches insert authed" on public.matches;
create policy "matches insert authed" on public.matches for insert with check (auth.role() = 'authenticated');

-- NOTE (rudimentary ELO, W-79): clients report results and update elo client-side,
-- so the profiles UPDATE policy is intentionally open to any authenticated user and
-- matches INSERT is open to authenticated users. Server-side validation / anti-cheat
-- is future work; do not tighten these policies until results are verified against
-- the lockstep checksum trail.
