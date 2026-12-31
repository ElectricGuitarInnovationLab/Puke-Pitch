# Contributing to Puke Pitch

Fork the [Puke Pitch repository](https://github.com/ElectricGuitarInnovationLab/Puke-Pitch)
and open a focused pull request. Discuss substantial changes to pitch
processing, saved plugin state or platform support with the maintainers first.

- Describe the change and list the tests, platforms and hosts you used.
- Follow the [build and test instructions](README.md#build-and-test).
  Run the test suite and check the affected plugin format in a host.
- For DSP changes, try mono and stereo input, sustained chords and pick
  attacks. Check pitch accuracy and listen for clicks during sweeps and
  buffer changes.
- For parameter changes, check that existing sessions restore their settings
  and automation. Verify the reported latency after changing the buffer.
- Follow the surrounding C++ formatting and the [branding guidelines](TRADEMARK.md)
  for modified distributions.

## Contributor License Agreement

Read the [Puke Studio Individual Contributor License Agreement for Puke Pitch](CONTRIBUTOR_LICENSE_AGREEMENT.md).
The agreement lets Puke Studio distribute contributions under the licensing
terms stated in the agreement while contributors retain ownership. Confirm
that you have the rights to submit your contribution and obtain any required
employer approval. Contact the maintainers if the entity agreement applies.

If a change includes material you do not own, identify its source, license,
and the parts you are submitting in the pull request so maintainers can review
them. Preserve required notices. [Third-party notices](THIRD_PARTY.md)

To record your agreement, post this exact comment on your pull request:

> I have read the CLA and I hereby sign it
