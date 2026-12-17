#!/bin/bash
cd "$(dirname "$0")"
rc=0
for spec in config.yaml:pass reject-pwm.yaml:fail reject-humidity.yaml:fail reject-kfd-idle.yaml:fail; do
  yaml="${spec%%:*}"
  want="${spec##*:}"
  if out=$(uvx esphome config "$yaml" 2>&1); then
    got=pass
  else
    got=fail
  fi
  if [ "$got" = "$want" ]; then
    echo "OK   $yaml -> $got"
  else
    echo "FAIL $yaml -> $got (expected $want)"
    echo "$out" | tail -5
    rc=1
  fi
done
exit $rc