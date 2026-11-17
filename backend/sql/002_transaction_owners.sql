-- Apply ONCE after 001. Legacy rows remain unowned; never infer their owner.
BEGIN;
ALTER TABLE transactions ADD COLUMN user_id TEXT
    CHECK (user_id IS NULL OR
        (length(CAST(user_id AS BLOB)) BETWEEN 1 AND 128 AND length(trim(user_id)) > 0));
CREATE INDEX transactions_user_date_idx ON transactions(user_id, date DESC, id DESC);
COMMIT;
