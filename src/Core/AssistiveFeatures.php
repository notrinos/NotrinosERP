<?php

namespace Notrinos\Core;

/** Deployment policy for the local ERP assistants. */
final class AssistiveFeatures
{
    /** Return whether the operator has explicitly enabled the assistants. */
    public static function enabled(): bool
    {
        global $SysPrefs;

        return ($SysPrefs->assistive_features_enabled ?? false) === true;
    }
}
