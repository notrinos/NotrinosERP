<?php
/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/
namespace Notrinos\Core;

/**
 * A page cannot work until something in the company is set up.
 *
 * The exception handler shows the page heading with its Help, the explanation and, for a user with the rights, a link to
 * the page that solves it. The exception message is for the log and for calling code.
 */
final class PageSetupNeeded extends \RuntimeException
{
	/** @var string What is missing, for the user. */
	public $explanation;
	/** @var string What to do, for the user. */
	public $advice;
	/** @var string Page that solves it, relative to the root. */
	public $page;
	/** @var string Name of that page. */
	public $page_name;
	/** @var string[] Security areas the user needs for that page. */
	public $areas;

	/**
	 * @param string   $message     Reason for the log and for calling code
	 * @param string   $explanation What is missing, for the user
	 * @param string   $advice      What to do, for the user
	 * @param string   $page        Page that solves it, relative to the root
	 * @param string   $page_name   Name of that page
	 * @param string[] $areas       Security areas the user needs for that page
	 */
	public function __construct($message, $explanation, $advice, $page, $page_name, $areas)
	{
		parent::__construct($message);
		$this->explanation = $explanation;
		$this->advice = $advice;
		$this->page = $page;
		$this->page_name = $page_name;
		$this->areas = $areas;
	}
}
