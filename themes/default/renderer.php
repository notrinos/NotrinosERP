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

/**
 * Modern semantic renderer with sidebar navigation and responsive shell.
 */
class renderer {
	/**
	 * Build inline SVG icon markup.
	 *
	 * @param string $name
	 * @param string $class_name
	 * @return string
	 */
	function icon_svg($name, $class_name = 'modern-icon') {
		return default_theme_icon($name, $class_name);
	}

	/**
	 * Build icon and label text content.
	 *
	 * @param string $icon_name
	 * @param string $label
	 * @return string
	 */
	function icon_label($icon_name, $label) {
		return $this->icon_svg($icon_name, 'modern-icon modern-link-icon')."<span class='modern-link-label'>".$label."</span>";
	}

	/**
	 * Return icon markup for menu function categories.
	 *
	 * @param int $menu
	 * @return string
	 */
	function menu_icon($menu) {
		global $SysPrefs;

		if ($SysPrefs->show_menu_category_icons) {
			if ($menu == MENU_TRANSACTION)
				$icon_name = 'activity';
			elseif ($menu == MENU_SYSTEM)
				$icon_name = 'database';
			elseif ($menu == MENU_UPDATE)
				$icon_name = 'refresh';
			elseif ($menu == MENU_INQUIRY)
				$icon_name = 'search';
			elseif ($menu == MENU_ENTRY)
				$icon_name = 'folder-plus';
			elseif ($menu == MENU_REPORT)
				$icon_name = 'file';
			elseif ($menu == MENU_MAINTENANCE)
				$icon_name = 'edit';
			elseif ($menu == MENU_SETTINGS)
				$icon_name = 'settings-list';
			else
				$icon_name = 'chevron-right';
		} else {
			$icon_name = 'chevron-right';
		}

		return $this->icon_svg($icon_name, 'modern-icon modern-link-icon');
	}

	/**
	 * Build app icon name by application id.
	 *
	 * @param string $application_id
	 * @return string
	 */
	function application_icon($application_id) {
		$application_icons = array(
			'crm' => 'headphones',
			'orders' => 'tag',
			'AP' => 'cart',
			'stock' => 'box',
			'manuf' => 'factory',
			'assets' => 'building',
			'proj' => 'map',
			'GL' => 'book',
			'hrm' => 'users',
			'store' => 'store',
			'system' => 'cog'
		);

		if (isset($application_icons[$application_id]))
			return $application_icons[$application_id];
		return 'box';
	}

	/**
	 * Render user dropdown menu with avatar icon and name.
	 *
	 * @param string $selected_application_id
	 * @return void
	 */
	function render_user_dropdown($selected_application_id) {
		global $path_to_root;

		$user_name = $_SESSION['wa_current_user']->name;
		$username = $_SESSION['wa_current_user']->username;

		echo "<div class='modern-user-dropdown'>";
		echo "<button class='modern-user-trigger' type='button' id='modern-user-trigger' aria-haspopup='true' aria-expanded='false'>";
		echo $this->icon_svg('user', 'modern-icon modern-user-icon');
		echo "<span class='modern-user-name'>" . htmlspecialchars($user_name) . "</span>";
		echo $this->icon_svg('chevron-down', 'modern-icon modern-toggle-icon');
		echo "</button>";
		echo "<div class='modern-user-menu' id='modern-user-menu'>";
		echo "<div class='modern-user-menu-header'>" . htmlspecialchars($user_name) . "</div>";
		echo "<a class='modern-user-menu-item' href='" . $path_to_root . "/admin/dashboard.php?sel_app=" . $selected_application_id . "'>" . $this->icon_label('layout', _('Dashboard')) . "</a>";
		$label = html_specials_encode(_('Report Catalog'));
		echo "<a class='modern-user-menu-item' href='".$path_to_root."/reporting/reports_main.php?Catalog=1' aria-label='".$label."'>".$this->icon_label('file-pdf', $label)."</a>";
		echo $this->local_help_link($selected_application_id, 'modern-user-menu-item');
		echo "<div class='modern-user-menu-divider'></div>";
		echo "<a class='modern-user-menu-item' href='" . $path_to_root . "/admin/display_prefs.php'>" . $this->icon_label('cog', _('Preferences')) . "</a>";
		echo "<a class='modern-user-menu-item' href='" . $path_to_root . "/admin/change_current_user_password.php?selected_id=" . htmlspecialchars($username) . "'>" . $this->icon_label('key', _('Change password')) . "</a>";
		echo "<div class='modern-user-menu-divider'></div>";
		echo "<a class='modern-user-menu-item modern-user-menu-logout' href='" . $path_to_root . "/access/logout.php'>" . $this->icon_label('logout', _('Logout')) . "</a>";
		echo "</div>";
		echo "</div>";
	}

	/**
	 * Build a contextual guide link for the user menu or a window without a menu.
	 *
	 * @param string $selected_application_id
	 * @param string $class_name
	 * @return string
	 */
	function local_help_link($selected_application_id, $class_name) {
		global $path_to_root;
		if (!isset($_SESSION['App']->applications))
			return '';

		$script = page_security_requested_script();
		if ($script === 'admin/user_guide.php')
			return '';

		$fixed_asset = match ($script) {
			'sales/sales_order_entry.php' => ($GLOBALS['help_context'] ?? null) === 'Fixed Assets Sale',
			'purchasing/po_entry_items.php' => ($GLOBALS['help_context'] ?? null) === 'Fixed Asset Purchase Invoice Entry',
			'inventory/transfers.php' => ($GLOBALS['help_context'] ?? null) === 'Fixed Assets Location Transfers',
			default => isset($_GET['FixedAsset']),
		};
		$target = \Notrinos\Navigation\ModuleGuides::target($script, $selected_application_id, $fixed_asset);
		$local_help = html_specials_encode($path_to_root.'/'.$target);
		$label = html_specials_encode(_('Help'));
		return "<a class='".$class_name."' aria-label='".$label."' href='".$local_help."'>".$this->icon_label('book', $label)."</a>";
	}

	/** Keep Online Help beside the title and provide local Help there only in windows without a menu. */
	function render_help_button($selected_application_id, $no_menu = false) {
		global $SysPrefs;
		// The installation wizard uses the theme without an application session.
		if (!isset($_SESSION['App']->applications))
			return;

		$local_help = $no_menu ? $this->local_help_link($selected_application_id, 'modern-topbar-link') : '';
		if ($local_help === '' && $SysPrefs->help_base_url == null)
			return;
		echo "<div class='modern-page-title-actions'>";
		echo $local_help;
		if ($SysPrefs->help_base_url != null) {
			$topic = http_response_code() === 403 && !isset($GLOBALS['help_context'])
				? \Notrinos\Navigation\ModuleGuides::deniedHelpTopic(page_security_requested_script())
				: null;
			$href = help_url($topic);
			$popup = $SysPrefs->use_popup_windows
				? ' onclick="if (typeof openWindow === \'function\') { openWindow(this.href, this.target); return false; }"' : '';
			$label = html_specials_encode(_('Online Help'));
			echo "<a class='modern-topbar-link' aria-label='".$label."' target='_blank' rel='noopener'".$popup." href='".$href."'>"
				.$this->icon_label('help-circle', $label)."</a>";
		}
		echo "</div>";
	}

	/**
	 * Render notification button with badge count and dropdown panel in the topbar.
	 *
	 * Fetches pending notification data from the notification manager and renders
	 * the bell icon with a badge showing total pending count, plus a dropdown
	 * panel listing recent notifications grouped by provider section.
	 *
	 * @return void
	 */
	function render_notification_button() {
		global $path_to_root;

		$manager = get_notification_manager();
		$total_count = $manager->getTotalCount();
		$sections = $manager->getSections(5);

		$badge_html = '';
		if ($total_count > 0) {
			$badge_count = $total_count > 99 ? '99+' : (string)$total_count;
			$badge_html = "<span class='modern-notification-badge' data-count='" . $badge_count . "'>" . $badge_count . "</span>";
		}

		echo "<div class='modern-notification-container'>";
		echo "<button id='modern-notification-trigger' class='modern-notification-button' type='button' aria-label='" . _('Notifications') . "' aria-haspopup='true' aria-expanded='false'>";
		echo $this->icon_svg('bell', 'modern-icon modern-notification-icon');
		echo $badge_html;
		echo "</button>";

		echo "<div id='modern-notification-panel' class='modern-notification-panel'>";
		echo "<div class='modern-notification-panel-header'>";
		echo "<span class='modern-notification-panel-title'>" . _('Notifications') . "</span>";
		if ($total_count > 0) {
			echo "<span class='modern-notification-panel-count'>" . sprintf(_('%d pending'), $total_count) . "</span>";
		}
		echo "</div>";

		$has_any_items = false;
		foreach ($sections as $section) {
			if (empty($section['items']))
				continue;

			$has_any_items = true;
			echo "<div class='modern-notification-section'>";
			echo "<div class='modern-notification-section-header'>";
			echo $this->icon_svg($section['icon'], 'modern-icon modern-notification-section-icon');
			echo "<span class='modern-notification-section-label'>" . $section['label'] . "</span>";
			if ($section['count'] > 0) {
				echo "<span class='modern-notification-section-count'>(" . $section['count'] . ")</span>";
			}
			echo "</div>";
			echo "<div class='modern-notification-items'>";
			foreach ($section['items'] as $item) {
				$item_type_class = '';
				if (isset($item['type']) && $item['type']) {
					$item_type_class = ' modern-notification-item-' . $item['type'];
				}
				echo "<a class='modern-notification-item" . $item_type_class . "' href='" . $item['url'] . "'>";
				echo "<div class='modern-notification-item-content'>";
				echo "<div class='modern-notification-item-title'>" . htmlspecialchars($item['title']) . "</div>";
				if (!empty($item['summary'])) {
					echo "<div class='modern-notification-item-summary'>" . htmlspecialchars($item['summary']) . "</div>";
				}
				echo "</div>";
				if (!empty($item['time'])) {
					echo "<div class='modern-notification-item-time'>" . $item['time'] . "</div>";
				}
				echo "</a>";
			}
			echo "</div>";
			echo "</div>";
		}

		if (!$has_any_items) {
			echo "<div class='modern-notification-empty'>";
			echo $this->icon_svg('bell-off', 'modern-icon modern-notification-empty-icon');
			echo "<span>" . _('No notifications') . "</span>";
			echo "</div>";
		}

		echo "<div class='modern-notification-panel-footer'>";
		echo "<a href='" . $path_to_root . "/admin/approval_inquiry.php' class='modern-notification-view-all'>" . _('View all notifications') . "</a>";
		echo "</div>";
		echo "</div>";
		echo "</div>";
	}

	/**
	 * Resolve branding assets for the active company.
	 *
	 * @return array
	 */
	function get_company_branding_details() {
		global $path_to_root, $db_connections, $SysPrefs;

		$company_id = user_company();
		$company_name = $db_connections[$company_id]['name'];
		$project_root = dirname(dirname(dirname(__FILE__)));
		$company_images_path = $project_root.'/company/'.$company_id.'/images';
		$logo_extensions = array('png', 'svg', 'jpg', 'jpeg', 'gif', 'webp');
		$logo_url = '';
		$preferred_logo = isset($SysPrefs->prefs['coy_logo']) ? trim($SysPrefs->prefs['coy_logo']) : '';

		if ($preferred_logo != '') {
			$preferred_logo = basename($preferred_logo);
			$preferred_logo_path = $company_images_path.'/'.$preferred_logo;
			if (is_file($preferred_logo_path)) {
				$logo_url = $path_to_root.'/company/'.$company_id.'/images/'.rawurlencode($preferred_logo);
				$logo_url .= '?v='.filemtime($preferred_logo_path);
			}
		}

		if ($logo_url == '') {
			foreach ($logo_extensions as $logo_extension) {
				$logo_file_name = 'logo.'.$logo_extension;
				$logo_file_path = $company_images_path.'/'.$logo_file_name;
				if (!file_exists($logo_file_path))
					continue;

				$logo_url = $path_to_root.'/company/'.$company_id.'/images/'.$logo_file_name;
				$logo_url .= '?v='.filemtime($logo_file_path);
				break;
			}
		}

		return array(
			'company_name' => $company_name,
			'logo_url' => $logo_url
		);
	}

	/**
	 * Render company branding beside the sidebar toggle.
	 *
	 * @param array $branding_details
	 * @return void
	 */
	function render_topbar_branding($branding_details) {
		$company_name = htmlspecialchars($branding_details['company_name'], ENT_QUOTES, 'UTF-8');

		echo "<div class='modern-branding".($branding_details['logo_url'] ? " modern-branding-has-logo" : " modern-branding-text-only")."'>";
		if ($branding_details['logo_url'])
			echo "<img class='modern-brand-logo' src='".$branding_details['logo_url']."' alt='".$company_name."'>";
		else
			echo "<span class='modern-brand-title'>".$company_name."</span>";
		echo "</div>";
	}

	/**
	 * Render the vertical application switcher in sidebar.
	 *
	 * @param array $applications
	 * @param string $selected_application_id
	 * @return void
	 */
	function render_sidebar_applications($applications, $selected_application_id) {
		global $path_to_root;

		add_access_extensions();

		$visible_applications = array();
		foreach ($applications as $application) {
			if (!$_SESSION['wa_current_user']->check_application_access($application))
				continue;

			$visible_applications[] = $application;
		}

		$app_switcher_classes = 'modern-app-switcher-region';
		$is_collapsible = count($visible_applications) > 9;
		if ($is_collapsible)
			$app_switcher_classes .= ' is-collapsible';

		echo "<div class='".$app_switcher_classes."'>";
		echo "<div class='modern-app-switcher-panel'>";
		echo "<ul class='modern-app-switcher'>";
		foreach ($visible_applications as $application) {
			$access = access_string($application->name);
			// DIM-NAM-001: access_string() already removed the hotkey marker; keep a literal ampersand ("Cost & Profit Tracking").
			$tooltip_text = htmlspecialchars(strip_tags($access[0]), ENT_QUOTES, 'UTF-8');
			$is_active = $selected_application_id == $application->id;
			echo "<li class='modern-app-item'>";
			echo "<a class='modern-app-link".(($is_active ? ' is-active' : ''))."' href='".$path_to_root."/admin/dashboard.php?sel_app=".$application->id."' title='".$tooltip_text."' data-tooltip='".$tooltip_text."' data-app-id='".$application->id."' ".$access[1].">";
			echo $this->icon_svg($this->application_icon($application->id), 'modern-icon modern-app-icon');
			echo "<span class='modern-app-label'>".$access[0]."</span>";
			echo '</a>';
			echo '</li>';
		}
		echo '</ul>';
		echo '</div>';
		echo '</div>';
	}

	/**
	 * Return selected app accent colors for contextual UI styling.
	 *
	 * @param string $selected_application_id
	 * @return array
	 */
	function application_theme_colors($selected_application_id) {
		$application_colors = array(
			'crm' => array('accent' => '#9b2424', 'soft' => '#ffeded'),
			'orders' => array('accent' => '#1e3a8a', 'soft' => '#dbeafe'),
			'AP' => array('accent' => '#0f766e', 'soft' => '#ccfbf1'),
			'stock' => array('accent' => '#925e12', 'soft' => '#FDEBD2'),
			'manuf' => array('accent' => '#014c4f', 'soft' => '#CCE5E6'),
			'assets' => array('accent' => '#714B67', 'soft' => '#E3DBE1'),
			'proj' => array('accent' => '#028377', 'soft' => '#CBF2EE'),
			'GL' => array('accent' => '#b45309', 'soft' => '#fef3c7'),
			'hrm' => array('accent' => '#c026d3', 'soft' => '#fae8ff'),
			'store' => array('accent' => '#028377', 'soft' => '#D9FDD3'),
			'system' => array('accent' => '#475569', 'soft' => '#f1f5f9')
		);

		if (isset($application_colors[$selected_application_id]))
			return $application_colors[$selected_application_id];

		return array('accent' => '#3f51b5', 'soft' => '#e8edff');
	}

	/**
	 * Render selected application module groups in sidebar.
	 *
	 * @param object $selected_application
	 * @return void
	 */
	function render_sidebar_modules($selected_application) {
		echo "<div class='modern-sidebar-modules'>";
		foreach ($selected_application->modules as $module) {
			if (!$_SESSION['wa_current_user']->check_module_access($module))
				continue;

			echo "<section class='modern-module-group is-expanded'>";
			echo "<button class='modern-module-toggle' type='button' aria-expanded='true'>";
			echo "<span class='modern-module-title'>".$module->name."</span>";
			echo $this->icon_svg('chevron-down', 'modern-icon modern-toggle-icon');
			echo "</button>";
			echo "<div class='modern-module-links'>";

			foreach ($module->lappfunctions as $app_function)
				$this->render_module_function_link($app_function, $selected_application->id);
			foreach ($module->rappfunctions as $app_function)
				$this->render_module_function_link($app_function, $selected_application->id);

			echo "</div>";
			echo "</section>";
		}
		echo '</div>';
	}

	/**
	 * Append selected app parameter to an internal link.
	 *
	 * @param string $link
	 * @param string $selected_application_id
	 * @return string
	 */
	function app_context_link($link, $selected_application_id) {
		if (!$selected_application_id || strpos($link, 'sel_app=') !== false)
			return $link;

		$delimiter = (strpos($link, '?') !== false) ? '&' : '?';
		return $link.$delimiter.'sel_app='.urlencode($selected_application_id);
	}

	/**
	 * Return startup redirect URL for theme-specific landing behavior.
	 *
	 * @param string $selected_application_id
	 * @param string $path_to_root
	 * @return string
	 */
	function startup_redirect_url($selected_application_id, $path_to_root) {
		if (!$selected_application_id)
			$selected_application_id = user_startup_tab();

		return $path_to_root.'/admin/dashboard.php?sel_app='.urlencode($selected_application_id);
	}

	/**
	 * Render a module function entry with access state.
	 *
	 * @param object $app_function
	 * @return void
	 */
	function render_module_function_link($app_function, $selected_application_id = '') {
		if ($app_function->label == '') {
			echo "<div class='modern-module-separator'></div>";
			return;
		}

		$icon = $this->menu_icon($app_function->category);
		$function_link = $this->app_context_link($app_function->link, $selected_application_id);
		if ($_SESSION['wa_current_user']->can_access_page($app_function->access))
			echo "<div class='modern-module-link'>".menu_link($function_link, $icon."<span class='modern-link-label'>".$app_function->label."</span>")."</div>";
		elseif (!$_SESSION['wa_current_user']->hide_inaccessible_menu_items())
			echo "<div class='modern-module-link modern-module-link-inactive'><span class='inactive'>".access_string($icon."<span class='modern-link-label'>".$app_function->label."</span>", true)."</span></div>";
	}

	/**
	 * Open framework page.
	 *
	 * @return void
	 */
	function wa_header() {
		page(_($help_context = 'Main Menu'), false, true);
	}

	/**
	 * Close framework page.
	 *
	 * @return void
	 */
	function wa_footer() {
		end_page(false, true);
	}

	/**
	 * Render the modern page shell header.
	 *
	 * @param string $title
	 * @param bool $no_menu
	 * @param bool $is_index
	 * @return void
	 */
	function menu_header($title, $no_menu, $is_index) {
		global $path_to_root, $db_connections;

		if (isset($_GET['sel_app']) && $_GET['sel_app'] != '')
			$selected_application_id = $_GET['sel_app'];
		elseif (isset($_SESSION['sel_app']) && $_SESSION['sel_app'] != '')
			$selected_application_id = $_SESSION['sel_app'];
		elseif (isset($_GET['application']) && $_GET['application'] != '')
			$selected_application_id = $_GET['application'];
		else
			$selected_application_id = 'orders';

		$_SESSION['sel_app'] = $selected_application_id;
		$selected_application = null;
		$applications = array();
		if (isset($_SESSION['App']) && is_object($_SESSION['App'])) {
			$applications = $_SESSION['App']->applications;
			if (isset($_SESSION['App']->applications[$selected_application_id]))
				$selected_application = $_SESSION['App']->applications[$selected_application_id];
			else
				$selected_application = $_SESSION['App']->get_selected_application();
		} else {
			$no_menu = true;
		}
		$page_title = $title;
		$branding_details = $this->get_company_branding_details();
		$search_placeholder = htmlspecialchars(_('Search menus and records'), ENT_QUOTES, 'UTF-8');
		if ($this->is_dashboard_page() && is_object($selected_application) && $selected_application->name != '') {
			$selected_application_title = access_string($selected_application->name, true);
			$page_title = $title.' / '.$selected_application_title;
		}
		$indicator = $path_to_root.'/themes/'.user_theme().'/images/ajax-loader.gif';

		$app_theme_colors = $this->application_theme_colors($selected_application_id);
		$app_shell_style = "--modern-app-accent: ".$app_theme_colors['accent']."; --modern-app-accent-soft: ".$app_theme_colors['soft'].";";

		echo "<div id='modern-app-shell' class='modern-app-shell' style='".$app_shell_style."'>";
		// Synchronous inline script: apply collapsed class before first paint
		// to prevent flash-of-expanded-sidebar when reloading with collapsed state.
		echo "<script>!function(){try{var s='modernSidebarCollapsed';if(window.localStorage.getItem(s)==='1'){var e=document.getElementById('modern-app-shell');if(e)e.classList.add('modern-sidebar-collapsed')}}catch(t){}}();</script>";

		if (!$no_menu) {
			echo "<a class='modern-skip-link' href='#modern-main-content'>"._('Skip to main content')."</a>";
			echo "<header class='modern-topbar'>";
			echo "<div class='modern-topbar-left'>";
			echo "<button id='modern-sidebar-toggle' class='modern-sidebar-toggle' type='button' aria-label='"._('Toggle navigation')."' aria-controls='modern-sidebar'>".$this->icon_svg('menu', 'modern-icon modern-toggle-icon')."</button>";
			$this->render_topbar_branding($branding_details);
			echo "</div>";
			echo "<div class='modern-topbar-center'>";
			echo "<div class='modern-header-search' role='search'>";
			echo $this->icon_svg('search', 'modern-icon modern-header-search-icon');
		$search_url = htmlspecialchars($path_to_root.'/access/record_search.php', ENT_QUOTES, 'UTF-8');
		$search_token = htmlspecialchars(ensure_csrf_token(), ENT_QUOTES, 'UTF-8');
		echo "<input type='text' class='modern-header-search-input' placeholder='".$search_placeholder."' data-placeholder-base='".$search_placeholder."' aria-label='"._('Search')."' data-record-search='".$search_url."' data-search-token='".$search_token."' autocomplete='off' spellcheck='false'>";
			echo "<button type='button' class='modern-header-search-clear' aria-label='"._('Clear search')."' hidden>&times;</button>";
			echo "<span class='modern-header-search-shortcut' aria-hidden='true'>/</span>";
			echo "</div>";
			echo "</div>";
			echo "<div class='modern-topbar-right'>";
			echo "<div id='modern-ajax-status' class='modern-ajax-status' data-kind='' aria-live='polite' aria-hidden='true'><img id='ajaxmark' class='modern-ajax-indicator' src='".$indicator."' style='visibility:hidden;' alt='ajaxmark'></div>";
			echo "<button id='modern-search-toggle' class='modern-search-toggle' type='button' aria-label='"._('Search')."'>".$this->icon_svg('search', 'modern-icon modern-search-toggle-icon')."</button>";
			$this->render_notification_button();
			$this->render_user_dropdown($selected_application_id);
			echo "</div>";
			echo "</header>";
			$this->render_search_index();

			echo "<div class='modern-shell'>";
			echo "<aside id='modern-sidebar' class='modern-sidebar' aria-label='"._('Main navigation')."'>";
			echo "<div class='modern-sidebar-header'>";
			echo "<span class='modern-sidebar-title'>"._('Applications')."</span>";
			echo '</div>';
			$this->render_sidebar_applications($applications, $selected_application_id);
			if (is_object($selected_application)) {
				echo "<div class='modern-sidebar-section-title'>".access_string($selected_application->name, true)."</div>";
				$this->render_sidebar_modules($selected_application);
			}
			echo "</aside>";
			echo "<div id='modern-sidebar-overlay' class='modern-sidebar-overlay'></div>";
			echo "<main class='modern-main-content' id='modern-main-content' tabindex='-1'>";
		} else {
			echo "<main class='modern-main-content modern-main-no-menu' id='modern-main-content' tabindex='-1'>";
			echo "<div class='modern-floating-indicator'><div id='modern-ajax-status' class='modern-ajax-status' data-kind='' aria-live='polite' aria-hidden='true'><img id='ajaxmark' class='modern-ajax-indicator' src='".$indicator."' style='visibility:hidden;' alt='ajaxmark'></div></div>";
		}

		// Render drop-right menu panels AFTER .modern-shell grid, outside its layout
		$this->render_dropmenu_panels($applications, $selected_application_id);

		if ($page_title && !$is_index) {
			echo "<section class='modern-page-title'>";
			echo "<div class='modern-page-title-main'>";
			echo "<h2>".$page_title."</h2>";
			if (user_hints())
				echo "<span id='hints' class='modern-page-hint'></span>";
			echo "</div>";
			$this->render_help_button($selected_application_id, $no_menu);
			echo "</section>";
		}
	}

	/**
	 * Check if the current page is the dashboard page.
	 *
	 * @return bool
	 */
	function is_dashboard_page() {
		if (!isset($_SERVER['SCRIPT_NAME']))
			return false;

		return basename($_SERVER['SCRIPT_NAME']) === 'dashboard.php';
	}

	/**
	 * Render footer and close page shell.
	 *
	 * @param bool $no_menu
	 * @param bool $is_index
	 * @return void
	 */
	function menu_footer($no_menu, $is_index) {
		global $version, $path_to_root, $Pagehelp, $Ajax, $SysPrefs, $db_connections;

		include_once($path_to_root.'/includes/date_functions.inc');

		if (!$no_menu && isset($_SESSION['wa_current_user'])) {
			$page_help_text = implode('; ', $Pagehelp);
			$Ajax->addUpdate(true, 'hotkeyshelp', $page_help_text);
			echo "<footer class='modern-footer'>";
			echo "<div class='modern-footer-left'>";
			echo "<span>".Today().' | '.Now()."</span>";
			echo "<span>".$db_connections[user_company()]['name']."</span>";
			echo "<span>".$_SERVER['SERVER_NAME']."</span>";
			echo "<span>".$_SESSION['wa_current_user']->name."</span>";
			echo "</div>";
			echo "<div class='modern-footer-right'>";
			echo "<span id='hotkeyshelp'>".$page_help_text."</span>";
			echo "<a target='_blank' href='".$SysPrefs->power_url."'>".$SysPrefs->app_title.' '.$version.' - '._('Theme:').' '.user_theme().show_users_online()."</a>";
			echo "</div>";
			echo "</footer>";
		}

		echo "</main>";
		if (!$no_menu)
			echo "</div>";
		echo "</div>";
	}

	/**
	 * Render selected application content cards on index.
	 *
	 * @param object $waapp
	 * @return void
	 */
	function display_applications(&$waapp) {
		$selected_application = $waapp->get_selected_application();
		if (!$_SESSION['wa_current_user']->check_application_access($selected_application))
			return;

		if (method_exists($selected_application, 'render_index')) {
			$selected_application->render_index();
			return;
		}

		echo "<section class='modern-workspace'>";
		echo "<header class='modern-workspace-header'>";
		echo "<h2 class='modern-workspace-title'>".access_string($selected_application->name, true)."</h2>";
		echo "<p class='modern-workspace-subtitle'>"._('Workspace')."</p>";
		echo "</header>";
		echo "<div class='modern-workspace-grid'>";

		foreach ($selected_application->modules as $module) {
			if (!$_SESSION['wa_current_user']->check_module_access($module))
				continue;
			echo "<article class='modern-module-card'>";
			echo "<h3 class='modern-module-card-title'>".$module->name."</h3>";
			echo "<div class='modern-module-card-links'>";
			foreach ($module->lappfunctions as $app_function)
				$this->render_workspace_link($app_function);
			foreach ($module->rappfunctions as $app_function)
				$this->render_workspace_link($app_function);
			echo "</div>";
			echo "</article>";
		}

		echo "</div>";
		echo "</section>";
	}

	/**
	 * Build a flat array of all accessible menu items for the search index.
	 *
	 * Each entry contains the label, link, application name, module name,
	 * and category so the client-side search can filter and display results
	 * without any server round-trip.
	 *
	 * @return array
	 */
	function build_search_index() {
		global $path_to_root;

		add_access_extensions();

		$applications = $_SESSION['App']->applications;
		$current_user = $_SESSION['wa_current_user'];
		$items = array();

		foreach ($applications as $application) {
			if (!$current_user->check_application_access($application))
				continue;

			// DIM-NAM-001: remove only the hotkey marker, so "Cost & Profit Tracking" and "Routes & Rules" keep their ampersand.
			$application_name = access_string($application->name, true);

			foreach ($application->modules as $module) {
				if (!$current_user->check_module_access($module))
					continue;

				$all_functions = array_merge($module->lappfunctions, $module->rappfunctions);
				foreach ($all_functions as $app_function) {
					if ($app_function->label == '' || !$current_user->can_access_page($app_function->access))
						continue;

					$function_link = $this->app_context_link($app_function->link, $application->id);
					$absolute_link = $path_to_root.'/'.$function_link;
					$clean_label = access_string(strip_tags($app_function->label), true);
					$items[] = array(
						'l' => $clean_label,
						'u' => $absolute_link,
						'a' => $application_name,
						'i' => $application->id,
						'm' => $module->name,
						'c' => $app_function->category
					);
				}
			}
		}

		return $items;
	}

	/**
	 * Output the search index as an inline JSON script tag and the results container.
	 *
	 * @return void
	 */
	function render_search_index() {
		$search_index = $this->build_search_index();
		echo "<script>window.__searchIndex=".json_encode($search_index, JSON_HEX_TAG | JSON_HEX_AMP).";</script>";
		echo "<div id='modern-search-results' class='modern-search-results' style='display:none;'></div>";
	}

	/**
	 * Render links used in workspace cards.
	 *
	 * @param object $app_function
	 * @return void
	 */
	function render_workspace_link($app_function) {
		if ($app_function->label == '')
			return;
		$icon = $this->menu_icon($app_function->category);
		$current_application_id = isset($_SESSION['sel_app']) ? $_SESSION['sel_app'] : '';
		$function_link = $this->app_context_link($app_function->link, $current_application_id);
		if ($_SESSION['wa_current_user']->can_access_page($app_function->access))
			echo "<div class='modern-workspace-link'>".menu_link($function_link, $icon."<span class='modern-link-label'>".$app_function->label."</span>")."</div>";
		elseif (!$_SESSION['wa_current_user']->hide_inaccessible_menu_items())
			echo "<div class='modern-workspace-link modern-workspace-link-inactive'><span class='inactive'>".access_string($icon."<span class='modern-link-label'>".$app_function->label."</span>", true)."</span></div>";
	}

	/**
	 * Render hidden drop-right menu panels for collapsed sidebar hover.
	 *
	 * Each panel contains the module groups and links for one application.
	 * These panels are hidden by default and shown via JavaScript when
	 * the user hovers over the corresponding app icon in collapsed mode.
	 *
	 * @param array  $applications
	 * @param string $selected_application_id
	 * @return void
	 */
	function render_dropmenu_panels($applications, $selected_application_id) {
		global $path_to_root;

		/**
		 * Bail out when there is no logged-in user or when the install wizard is
		 * active (config_db.php missing).  Even when $_SESSION['wa_current_user'] is
		 * still present from a previous session, the drop-right panels are
		 * meaningless in that context and accessing $_SESSION['wa_current_user']
		 * methods without a full application bootstrap would cause a fatal
		 * error or white-screen install winzard.
		 */
		if (!isset($_SESSION['wa_current_user']) || !file_exists($path_to_root.'/config_db.php'))
			return;

		add_access_extensions();

		echo "<div id='modern-dropmenu-container' class='modern-dropmenu-container'>";

		foreach ($applications as $application) {
			if (!$_SESSION['wa_current_user']->check_application_access($application))
				continue;

			$panel_id = 'modern-dropmenu-' . $application->id;

			echo "<div id='" . $panel_id . "' class='modern-app-dropmenu' data-app-id='" . $application->id . "'>";

			foreach ($application->modules as $module) {
				if (!$_SESSION['wa_current_user']->check_module_access($module))
					continue;

				$has_items = false;
				$items_html = '';

				foreach ($module->lappfunctions as $app_function) {
					if ($app_function->label == '')
						continue;
					$has_items = true;
					$link = $this->app_context_link($app_function->link, $application->id);
					$icon = $this->menu_icon($app_function->category);
					if ($_SESSION['wa_current_user']->can_access_page($app_function->access)) {
						$items_html .= "<div class='modern-dropmenu-link'>"
							. menu_link($link, $icon . "<span class='modern-link-label'>" . $app_function->label . "</span>")
							. "</div>";
					} elseif (!$_SESSION['wa_current_user']->hide_inaccessible_menu_items()) {
						$items_html .= "<div class='modern-dropmenu-link modern-dropmenu-link-inactive'><span class='inactive'>"
							. access_string($icon . "<span class='modern-link-label'>" . $app_function->label . "</span>", true)
							. "</span></div>";
					}
				}

				foreach ($module->rappfunctions as $app_function) {
					if ($app_function->label == '')
						continue;
					$has_items = true;
					$link = $this->app_context_link($app_function->link, $application->id);
					$icon = $this->menu_icon($app_function->category);
					if ($_SESSION['wa_current_user']->can_access_page($app_function->access)) {
						$items_html .= "<div class='modern-dropmenu-link'>"
							. menu_link($link, $icon . "<span class='modern-link-label'>" . $app_function->label . "</span>")
							. "</div>";
					} elseif (!$_SESSION['wa_current_user']->hide_inaccessible_menu_items()) {
						$items_html .= "<div class='modern-dropmenu-link modern-dropmenu-link-inactive'><span class='inactive'>"
							. access_string($icon . "<span class='modern-link-label'>" . $app_function->label . "</span>", true)
							. "</span></div>";
					}
				}

				if ($has_items) {
					echo "<div class='modern-dropmenu-section'>";
					echo "<div class='modern-dropmenu-section-title'>" . $module->name . "</div>";
					echo "<div class='modern-dropmenu-links'>";
					echo $items_html;
					echo "</div>";
					echo "</div>";
				}
			}

			echo "</div>";
		}

		echo "</div>";
	}
}
