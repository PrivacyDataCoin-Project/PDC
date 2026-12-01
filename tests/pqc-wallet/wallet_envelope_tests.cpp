#include "wallet_envelope.h"

#include "gtest/gtest.h"

using pdc_wallet_experiment::bytes;

TEST(wallet_envelope, round_trip_uses_unique_salts_and_nonces)
{
  const bytes original = {0, 1, 2, 0xff, 0};
  const bytes first = pdc_wallet_experiment::seal(original, "passphrase");
  const bytes second = pdc_wallet_experiment::seal(original, "passphrase");
  EXPECT_NE(first, second);

  bytes recovered;
  ASSERT_TRUE(pdc_wallet_experiment::open(first, "passphrase", recovered));
  EXPECT_EQ(recovered, original);
  ASSERT_TRUE(pdc_wallet_experiment::open(second, "passphrase", recovered));
  EXPECT_EQ(recovered, original);
}

TEST(wallet_envelope, rejects_wrong_password_and_modified_sections)
{
  const bytes original = {1, 2, 3};
  const bytes envelope = pdc_wallet_experiment::seal(original, "correct");
  const bytes sentinel = {9};
  bytes recovered = sentinel;
  EXPECT_FALSE(pdc_wallet_experiment::open(envelope, "wrong", recovered));
  EXPECT_EQ(recovered, sentinel);

  for (const std::size_t index : {std::size_t(0), std::size_t(8), std::size_t(24),
                                   std::size_t(36), envelope.size() - 1})
  {
    bytes changed = envelope;
    changed[index] ^= 1;
    EXPECT_FALSE(pdc_wallet_experiment::open(changed, "correct", recovered)) << index;
    EXPECT_EQ(recovered, sentinel);
  }
  bytes truncated = envelope;
  truncated.pop_back();
  EXPECT_FALSE(pdc_wallet_experiment::open(truncated, "correct", recovered));
  EXPECT_EQ(recovered, sentinel);

  bytes extended = envelope;
  extended.push_back(0);
  EXPECT_FALSE(pdc_wallet_experiment::open(extended, "correct", recovered));
  EXPECT_EQ(recovered, sentinel);
}

TEST(wallet_envelope, handles_empty_plaintext_and_rejects_short_input)
{
  const bytes envelope = pdc_wallet_experiment::seal({}, "password");
  bytes recovered = {1};
  ASSERT_TRUE(pdc_wallet_experiment::open(envelope, "password", recovered));
  EXPECT_TRUE(recovered.empty());
  EXPECT_FALSE(pdc_wallet_experiment::open({}, "password", recovered));
}
