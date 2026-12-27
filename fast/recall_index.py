"""Prototype for confirmed, topic-indexed memories. One connection per worker."""
import sqlite3
from time import time
from typing import NamedTuple

SCHEMA = """
CREATE TABLE IF NOT EXISTS facts(
 id INTEGER PRIMARY KEY,
 profile TEXT NOT NULL, topic TEXT NOT NULL, field TEXT NOT NULL,
 summary_ja TEXT NOT NULL CHECK(length(summary_ja) BETWEEN 1 AND 160),
 expires INTEGER,
 UNIQUE(profile,topic,field)
);
CREATE INDEX IF NOT EXISTS by_topic ON facts(profile,topic,id DESC);
CREATE INDEX IF NOT EXISTS by_expiry ON facts(expires) WHERE expires IS NOT NULL;
"""
class Budget(NamedTuple):
    topics: int
    candidates: int
    facts: int
    tokens: int


BUDGETS = (
    Budget(0, 0, 0, 0),
    Budget(1, 4, 1, 48),
    Budget(4, 8, 2, 240),
    Budget(8, 16, 4, 360),
)
DEFAULT_DEPTH = 2


def budget(depth):
    if type(depth) is not int or not 0 <= depth < len(BUDGETS):
        raise ValueError("memory_depth must be 0..3")
    return BUDGETS[depth]


LOOKUP = """SELECT id, summary_ja, expires FROM facts
 WHERE profile=? AND topic=? ORDER BY id DESC LIMIT ?"""


def connect(path):
    db = sqlite3.connect(path, timeout=0.01)
    db.execute("PRAGMA journal_mode=WAL")
    db.executescript(SCHEMA)
    return db


def remember(db, profile, topic, field, summary, *, confirmed, expires=None):
    if confirmed is not True:
        raise ValueError("explicit confirmation required")
    if not all(x.strip() for x in (profile, topic, field, summary)):
        raise ValueError("empty fact")
    with db:
        db.execute("""INSERT INTO facts(profile,topic,field,summary_ja,expires)
            VALUES(?,?,?,?,?) ON CONFLICT(profile,topic,field) DO UPDATE SET
            summary_ja=excluded.summary_ja, expires=excluded.expires""",
            (profile,topic,field,summary,expires))


def recall(db, profile, topics, *, enabled=True, now=None, depth=DEFAULT_DEPTH):
    """Ordered topics supplied by the caller. Bounded recency, no history scan."""
    limits = budget(depth)
    if not enabled or not limits.facts:
        return []
    now = time() if now is None else now
    result = []
    for topic in dict.fromkeys(topics[:limits.topics]):
        for key, text, expires in db.execute(LOOKUP, (profile, topic, limits.candidates)):
            if expires is None or expires > now:
                result.append((key, text))
                if len(result) == limits.facts:
                    return result
    return result


def fit(facts, count_tokens, *, depth=DEFAULT_DEPTH):
    """Use the deployed model tokenizer. Never truncate a fact mid-sentence."""
    limits = budget(depth)
    block = ""
    for _, summary in facts[:limits.facts]:
        candidate = block + "\n・" + summary
        if count_tokens(candidate) <= limits.tokens:
            block = candidate
    return block


def expire_batch(db, now=None):
    # Maintenance worker only. Readers independently check expiry as well.
    with db:
        return db.execute('''DELETE FROM facts WHERE id IN (
            SELECT id FROM facts WHERE expires <= ? ORDER BY expires LIMIT 256
        )''', (time() if now is None else now,)).rowcount
