#import "StrappySessionOptionsTableViewController.h"

#import "StrappyAppearance.h"
#import "StrappyModelCellFormatter.h"
#import "XPUIKit.h"

static const NSUInteger kStrappyRoundLimitSliderMinimum = 20U;
static const NSUInteger kStrappyRoundLimitSliderMaximum = 200U;
static const NSUInteger kStrappyRoundLimitSliderStep = 10U;

static NSArray *StrappyPromptSearchProviders(void)
{
  return [NSArray arrayWithObjects:
    StrappyWebProviderAuto,
    StrappyWebProviderNative,
    StrappyWebProviderExa,
    StrappyWebProviderParallel,
    nil];
}

static NSString *StrappyPromptWebProviderTitle(NSString *webProvider)
{
  if ([webProvider isEqualToString:StrappyWebProviderAuto]) {
    return NSLocalizedString(@"Auto", nil);
  }
  if ([webProvider isEqualToString:StrappyWebProviderNative]) {
    return NSLocalizedString(@"Native", nil);
  }
  if ([webProvider isEqualToString:StrappyWebProviderExa]) {
    return @"Exa";
  }
  if ([webProvider isEqualToString:StrappyWebProviderParallel]) {
    return @"Parallel";
  }
  return NSLocalizedString(@"None", nil);
}

static NSString *StrappyMessageModelStringForRow(NSDictionary *row,
                                                 NSString *key)
{
  id value;

  if (![row isKindOfClass:[NSDictionary class]]) {
    return @"";
  }

  value = [row objectForKey:key];
  return [value isKindOfClass:[NSString class]] ? value : @"";
}

static NSString *StrappyMessageModelDisplayNameForRow(NSDictionary *row)
{
  NSString *name;
  NSString *modelIdentifier;

  name = StrappyMessageModelStringForRow(row, @"name");
  if ([name length] > 0U) {
    return name;
  }

  modelIdentifier = StrappyMessageModelStringForRow(row, @"id");
  return ([modelIdentifier length] > 0U)
    ? modelIdentifier
    : NSLocalizedString(@"Model", nil);
}

static NSDictionary *StrappyPromptSelectedModel(NSArray *models,
                                                StrappySessionOptions *options)
{
  NSString *selectedIdentifier;
  NSDictionary *model;

  selectedIdentifier = [options modelIdentifier];
  for (model in models) {
    if ([StrappyMessageModelStringForRow(model, @"id")
          isEqualToString:selectedIdentifier]) {
      return model;
    }
  }
  return nil;
}

static NSDictionary *StrappyPromptAccountForIdentifier(NSArray *accounts,
                                                        NSString *identifier)
{
  NSDictionary *account;

  for (account in accounts) {
    if ([StrappyMessageModelStringForRow(account, @"id")
          isEqualToString:identifier]) {
      return account;
    }
  }
  return nil;
}

static BOOL StrappyPromptModelBoolean(NSDictionary *model,
                                      NSString *key,
                                      BOOL fallback)
{
  NSNumber *value;

  value = [model objectForKey:key];
  return [value isKindOfClass:[NSNumber class]] ? [value boolValue] : fallback;
}

static BOOL StrappyPromptModelIsUsable(NSDictionary *model)
{
  NSString *providerIdentifier;
  NSString *accountIdentifier;
  NSDictionary *credentialStatus;

  providerIdentifier =
    StrappyMessageModelStringForRow(model, @"provider_id");
  if (![providerIdentifier isEqualToString:@"openai_chatgpt"]) {
    return YES;
  }
  if (![StrappySession isChatGPTProviderEnabled]) {
    return NO;
  }
  accountIdentifier = [StrappySession
    designatedProviderAccountIdentifierForProviderIdentifier:providerIdentifier
    error:NULL];
  if ([accountIdentifier length] == 0U) {
    return NO;
  }
  credentialStatus = [StrappySession
    credentialStatusForProviderAccountIdentifier:accountIdentifier error:NULL];
  /* A catalog invalidation starts a new credential read. Pending is not
   * signed out; the completion notification refreshes confirmed availability. */
  return (credentialStatus == nil) ||
    [[credentialStatus objectForKey:@"present"] boolValue];
}

static NSDictionary *StrappyPromptFirstUsableModelForProvider(
    NSArray *models, NSString *providerIdentifier)
{
  NSDictionary *model;

  for (model in models) {
    if ([StrappyMessageModelStringForRow(model, @"provider_id")
          isEqualToString:providerIdentifier] &&
        StrappyPromptModelIsUsable(model)) {
      return model;
    }
  }
  return nil;
}

@class StrappySessionOptionsTableViewController;

enum {
  kStrappyPromptOptionsSectionAccounts = 0,
  kStrappyPromptOptionsSectionModels,
  kStrappyPromptOptionsSectionAssistantSet,
  kStrappyPromptOptionsSectionAvailableTools,
  kStrappyPromptOptionsSectionLimits,
  kStrappyPromptOptionsSectionSearchProvider,
  kStrappyPromptOptionsSectionCount
};

enum {
  kStrappyPromptOptionsLimitRowLimitToOneTool = 0,
  kStrappyPromptOptionsLimitRowAnswerQuality,
  kStrappyPromptOptionsLimitRowRoundLimit,
  kStrappyPromptOptionsLimitRowCount
};

static NSUInteger StrappyPromptSnapSliderRoundLimit(double value)
{
  NSUInteger limit;

  if (value <= (double)kStrappyRoundLimitSliderMinimum) {
    return kStrappyRoundLimitSliderMinimum;
  }
  if (value >= (double)kStrappyRoundLimitSliderMaximum) {
    return kStrappyRoundLimitSliderMaximum;
  }
  limit = (NSUInteger)(
    (value / (double)kStrappyRoundLimitSliderStep) + 0.5) *
    kStrappyRoundLimitSliderStep;
  return limit;
}

@interface StrappySessionOptionsTableViewController ()
@property (nonatomic, assign) id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
@property (nonatomic, copy) NSArray *assistantSets;
@property (nonatomic, strong) NSMutableDictionary *accessoryCells;
@property (nonatomic, copy) NSArray *accounts;
@property (nonatomic, copy) NSArray *models;
@property (nonatomic, copy) NSDictionary *officialAccountModels;
@property (nonatomic, copy) StrappySessionOptions *sessionOptions;
@property (nonatomic, strong) UISwitch *webSearchSwitch;
@property (nonatomic, strong) UISwitch *bashSwitch;
@property (nonatomic, strong) UISwitch *limitToOneToolSwitch;
@property (nonatomic, strong) UISwitch *answerQualitySwitch;
@property (nonatomic, strong) UIView *roundLimitControlView;
@property (nonatomic, strong) UISlider *roundLimitSlider;
@property (nonatomic, strong) UILabel *roundLimitValueLabel;
@property (nonatomic, assign) BOOL presentedModally;
- (instancetype)initWithOptionsDelegate:
    (id<StrappySessionOptionsTableViewControllerDelegate>)optionsDelegate
                       presentedModally:(BOOL)presentedModally;
- (void)reloadOptionsSnapshot;
- (void)reloadOptionsFromDelegate;
- (NSString *)selectedProviderIdentifier;
- (NSArray *)modelsForSelectedAccount;
- (NSArray *)modelsForAccountIdentifier:(NSString *)identifier;
- (BOOL)supportsWebSearch;
- (BOOL)supportsSearchProvider;
- (void)updateRoundLimitControlValues;
- (NSUInteger)updateRoundLimitDisplayForSlider:(UISlider *)slider;
- (void)persistRoundLimit:(NSUInteger)limit;
@end

@implementation StrappySessionOptionsTableViewController
/* UIKit can create a replacement row before retiring the old cell. Keep one
 * owner for each controller-owned control, even before its view is attached.
 * Otherwise two cells repeatedly reclaim the same accessory during layout. */
- (void)bindAccessory:(UIView *)control toCell:(UITableViewCell *)cell;
{
  if (![self accessoryCells]) [self setAccessoryCells:[NSMutableDictionary dictionary]];
  NSValue *key = [NSValue valueWithNonretainedObject:control];
  UITableViewCell *old = [[self accessoryCells] objectForKey:key];
  if (old != cell) [old setAccessoryView:nil];
  [cell setAccessoryView:control];
  [[self accessoryCells] setObject:cell forKey:key];
}

- (NSArray *)collectionIdentifiersForSection:(NSInteger)section
{
  if (section == kStrappyPromptOptionsSectionAccounts) return [[self accounts] valueForKey:@"id"];
  if (section == kStrappyPromptOptionsSectionAssistantSet) return [[self assistantSets] valueForKey:@"id"];
  if (section == kStrappyPromptOptionsSectionModels) return [[self modelsForSelectedAccount] valueForKey:@"id"];
  return [self collectionFixedIdentifiersForSection:section];
}

- (instancetype)initWithOptionsDelegate:
    (id<StrappySessionOptionsTableViewControllerDelegate>)optionsDelegate
                       presentedModally:(BOOL)presentedModally
{
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    [self setOptionsDelegate:optionsDelegate];
    [self setPresentedModally:presentedModally];
    [[self navigationItem] setTitle:NSLocalizedString(@"Session Options", nil)];
    [self reloadOptionsSnapshot];
    [[NSNotificationCenter defaultCenter]
      addObserver:self
         selector:@selector(credentialStatusDidChange:)
             name:StrappyCredentialStatusDidChangeNotification
           object:nil];
  }
  return self;
}

- (void)viewDidLoad
{
  UISwitch *webSearchSwitch;
  UISwitch *bashSwitch;
  UISwitch *limitToOneToolSwitch;
  UISwitch *answerQualitySwitch;
  UIView *roundLimitControlView;
  UISlider *roundLimitSlider;
  UILabel *roundLimitValueLabel;

  [super viewDidLoad];

  webSearchSwitch = [[UISwitch alloc] initWithFrame:CGRectZero];
  [webSearchSwitch addTarget:self
                      action:@selector(webSearchSwitchChanged:)
            forControlEvents:UIControlEventValueChanged];
  [self setWebSearchSwitch:webSearchSwitch];

  bashSwitch = [[UISwitch alloc] initWithFrame:CGRectZero];
  [bashSwitch addTarget:self
                 action:@selector(bashSwitchChanged:)
       forControlEvents:UIControlEventValueChanged];
  [self setBashSwitch:bashSwitch];

  limitToOneToolSwitch = [[UISwitch alloc] initWithFrame:CGRectZero];
  [limitToOneToolSwitch addTarget:self
                           action:@selector(limitToOneToolSwitchChanged:)
                 forControlEvents:UIControlEventValueChanged];
  [self setLimitToOneToolSwitch:limitToOneToolSwitch];

  answerQualitySwitch = [[UISwitch alloc] initWithFrame:CGRectZero];
  [answerQualitySwitch addTarget:self
                          action:@selector(answerQualitySwitchChanged:)
                forControlEvents:UIControlEventValueChanged];
  [self setAnswerQualitySwitch:answerQualitySwitch];

  roundLimitControlView = [[UIView alloc]
    initWithFrame:CGRectMake(0.0f, 0.0f, 168.0f, 44.0f)];
  [roundLimitControlView setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
  [roundLimitControlView setBackgroundColor:[UIColor clearColor]];

  roundLimitSlider = [[UISlider alloc]
    initWithFrame:CGRectMake(0.0f, 7.0f, 124.0f, 30.0f)];
  [roundLimitSlider setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
  [roundLimitSlider setMinimumValue:
    (float)kStrappyRoundLimitSliderMinimum];
  [roundLimitSlider setMaximumValue:
    (float)kStrappyRoundLimitSliderMaximum];
  [roundLimitSlider setContinuous:YES];
  [roundLimitSlider setAccessibilityLabel:
    NSLocalizedString(@"Round Limit", nil)];
  [roundLimitSlider addTarget:self
                       action:@selector(roundLimitSliderChanged:)
             forControlEvents:UIControlEventValueChanged];
  [roundLimitSlider addTarget:self
                       action:@selector(roundLimitSliderEditingDidEnd:)
             forControlEvents:UIControlEventTouchUpInside |
                              UIControlEventTouchUpOutside |
                              UIControlEventTouchCancel];
  [roundLimitControlView addSubview:roundLimitSlider];

  roundLimitValueLabel = [[UILabel alloc]
    initWithFrame:CGRectMake(130.0f, 7.0f, 38.0f, 30.0f)];
  [roundLimitValueLabel setAutoresizingMask:
    UIViewAutoresizingFlexibleLeftMargin];
  [roundLimitValueLabel setBackgroundColor:[UIColor clearColor]];
  [roundLimitValueLabel setFont:[UIFont systemFontOfSize:14.0f]];
  [roundLimitValueLabel setTextColor:[UIColor darkGrayColor]];
  [roundLimitValueLabel XP_setTextAlignmentCenter];
  [roundLimitControlView addSubview:roundLimitValueLabel];

  [self setRoundLimitControlView:roundLimitControlView];
  [self setRoundLimitSlider:roundLimitSlider];
  [self setRoundLimitValueLabel:roundLimitValueLabel];

  [self reloadOptionsFromDelegate];

  if ([self presentedModally]) {
    [[self navigationItem] setRightBarButtonItem:
      [[UIBarButtonItem alloc]
        initWithBarButtonSystemItem:UIBarButtonSystemItemDone
                             target:self
                             action:@selector(doneAction:)]];
    [StrappyAppearance applyLegacyTintToBarButtonItem:
      [[self navigationItem] rightBarButtonItem]];
  }
}

- (void)reloadOptionsSnapshot
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;

  optionsDelegate = [self optionsDelegate];
  [self setAccounts:
    (optionsDelegate != nil)
      ? [optionsDelegate currentProviderAccounts]
      : [NSArray array]];
  [self setAssistantSets:
    (optionsDelegate != nil)
      ? [optionsDelegate currentAssistantSets]
      : [NSArray array]];
  [self setModels:
    (optionsDelegate != nil)
      ? [optionsDelegate currentAllowedModels]
      : [NSArray array]];
  [self setOfficialAccountModels:[StrappySession
    officialModelCatalogsForAccounts:[self accounts]]];
  [self setSessionOptions:(optionsDelegate != nil)
    ? [optionsDelegate sessionOptions] : nil];
}

- (void)reloadOptionsFromDelegate
{
  [self reloadOptionsSnapshot];
  [self refreshOptionValues];
}

- (void)credentialStatusDidChange:(NSNotification *)notification
{
  (void)notification;
  if ([self isViewLoaded]) {
    [self refreshCollection];
  }
}

- (void)refreshOptionValues
{
  NSDictionary *selectedModel;
  BOOL hostedToolsEnabled;
  BOOL localFunctionsEnabled;

  [self setSessionOptions:[[self optionsDelegate] sessionOptions]];
  selectedModel = StrappyPromptSelectedModel([self models],
                                              [self sessionOptions]);
  hostedToolsEnabled = StrappyPromptModelBoolean(selectedModel,
                                                  @"hosted_tools_enabled",
                                                  YES);
  localFunctionsEnabled = StrappyPromptModelBoolean(selectedModel,
                                                     @"local_functions_enabled",
                                                     YES);
  [[self webSearchSwitch]
    setOn:[self supportsWebSearch] && hostedToolsEnabled &&
      [[self sessionOptions] webSearchEnabled]
  animated:NO];
  [[self webSearchSwitch]
    setEnabled:[self supportsWebSearch] && hostedToolsEnabled];
  [[self bashSwitch]
    setOn:localFunctionsEnabled && [[self sessionOptions] bashEnabled]
  animated:NO];
  [[self bashSwitch] setEnabled:localFunctionsEnabled];
  [[self limitToOneToolSwitch]
    setOn:[[self sessionOptions] limitToOneTool]
  animated:NO];
  [[self answerQualitySwitch]
    setOn:[[self sessionOptions] answerQualityEnabled]
  animated:NO];
  [self updateRoundLimitControlValues];
  [self refreshCollection];
}

- (NSString *)selectedProviderIdentifier
{
  NSDictionary *account;

  account = StrappyPromptAccountForIdentifier(
    [self accounts], [[self sessionOptions] providerAccountIdentifier]);
  return StrappyMessageModelStringForRow(account, @"provider_id");
}

- (NSArray *)modelsForAccountIdentifier:(NSString *)identifier;
{
  NSArray *models = ([identifier length] > 0U) ?
    [[self officialAccountModels] objectForKey:identifier] : nil;
  return models != nil ? models : [self models];
}

- (NSArray *)modelsForSelectedAccount
{
  NSMutableArray *filteredModels;
  NSString *providerIdentifier;
  NSDictionary *model;

  providerIdentifier = [self selectedProviderIdentifier];
  filteredModels = [NSMutableArray array];
  for (model in [self modelsForAccountIdentifier:
                 [[self sessionOptions] providerAccountIdentifier]]) {
    if ([StrappyMessageModelStringForRow(model, @"provider_id")
          isEqualToString:providerIdentifier]) {
      [filteredModels addObject:model];
    }
  }
  return filteredModels;
}

- (BOOL)supportsWebSearch
{
  NSString *providerIdentifier;

  providerIdentifier = [self selectedProviderIdentifier];
  return [providerIdentifier isEqualToString:@"openrouter"] ||
    [providerIdentifier isEqualToString:@"openai_chatgpt"] ||
    [providerIdentifier isEqualToString:@"openai_chatgpt_official"];
}

- (BOOL)supportsSearchProvider
{
  return [[self selectedProviderIdentifier]
    isEqualToString:@"openrouter"];
}

- (void)updateRoundLimitControlValues
{
  NSUInteger limit;

  limit = StrappyPromptSnapSliderRoundLimit(
    (double)[[self sessionOptions] roundLimit]);
  [[self roundLimitSlider] setValue:(float)limit animated:NO];
  [[self roundLimitValueLabel] setText:[NSString stringWithFormat:
    @"%lu", (unsigned long)limit]];
}

- (void)doneAction:(id)sender
{
  (void)sender;
  [[self optionsDelegate] dismissOptionsControllerAnimated:YES];
}

- (void)webSearchSwitchChanged:(UISwitch *)sender
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
  StrappySessionOptions *options;

  optionsDelegate = [self optionsDelegate];
  if (![self supportsWebSearch] || !StrappyPromptModelBoolean(
        StrappyPromptSelectedModel([self models], [self sessionOptions]),
        @"hosted_tools_enabled",
        YES)) {
    [sender setOn:NO animated:YES];
    return;
  }
  if (optionsDelegate != nil) {
    options = [[optionsDelegate sessionOptions] copy];
    [options setWebSearchEnabled:[sender isOn]];
    (void)[optionsDelegate updateSessionOptions:options
                                           changedFields:
                                             StrappySessionOptionWebSearch];
    [self setSessionOptions:[optionsDelegate sessionOptions]];
  }
  [sender setOn:[[self sessionOptions] webSearchEnabled] animated:YES];
  [self refreshCollection];
}

- (void)bashSwitchChanged:(UISwitch *)sender
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
  StrappySessionOptions *options;

  optionsDelegate = [self optionsDelegate];
  if (optionsDelegate != nil) {
    options = [[optionsDelegate sessionOptions] copy];
    [options setBashEnabled:[sender isOn]];
    (void)[optionsDelegate updateSessionOptions:options
                                           changedFields:
                                             StrappySessionOptionBash];
    [self setSessionOptions:[optionsDelegate sessionOptions]];
  }
  [sender setOn:[[self sessionOptions] bashEnabled] animated:YES];
  [sender setEnabled:StrappyPromptModelBoolean(
    StrappyPromptSelectedModel([self models], [self sessionOptions]),
    @"local_functions_enabled",
    YES)];
}

- (void)limitToOneToolSwitchChanged:(UISwitch *)sender
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
  StrappySessionOptions *options;

  optionsDelegate = [self optionsDelegate];
  if (optionsDelegate != nil) {
    options = [[optionsDelegate sessionOptions] copy];
    [options setLimitToOneTool:[sender isOn]];
    (void)[optionsDelegate updateSessionOptions:options
                                           changedFields:
                                             StrappySessionOptionLimitToOneTool];
    [self setSessionOptions:[optionsDelegate sessionOptions]];
  }
  [sender setOn:[[self sessionOptions] limitToOneTool] animated:YES];
}

- (void)roundLimitSliderChanged:(UISlider *)sender
{
  NSUInteger limit;

  limit = [self updateRoundLimitDisplayForSlider:sender];
  if (![sender isTracking]) {
    [self persistRoundLimit:limit];
  }
}

- (void)roundLimitSliderEditingDidEnd:(UISlider *)sender
{
  [self persistRoundLimit:
    [self updateRoundLimitDisplayForSlider:sender]];
}

- (NSUInteger)updateRoundLimitDisplayForSlider:(UISlider *)slider
{
  NSUInteger limit;

  limit = StrappyPromptSnapSliderRoundLimit((double)[slider value]);
  [slider setValue:(float)limit animated:NO];
  [[self roundLimitValueLabel] setText:[NSString stringWithFormat:
    @"%lu", (unsigned long)limit]];
  return limit;
}

- (void)persistRoundLimit:(NSUInteger)limit
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
  StrappySessionOptions *options;

  optionsDelegate = [self optionsDelegate];
  if ((optionsDelegate != nil) &&
      (limit != [[self sessionOptions] roundLimit])) {
    options = [[optionsDelegate sessionOptions] copy];
    [options setRoundLimit:limit];
    (void)[optionsDelegate updateSessionOptions:options
                                           changedFields:
                                             StrappySessionOptionRoundLimit];
    [self setSessionOptions:[optionsDelegate sessionOptions]];
  }
  [self updateRoundLimitControlValues];
}

- (void)answerQualitySwitchChanged:(UISwitch *)sender
{
  id<StrappySessionOptionsTableViewControllerDelegate> optionsDelegate;
  StrappySessionOptions *options;

  optionsDelegate = [self optionsDelegate];
  if (optionsDelegate != nil) {
    options = [[optionsDelegate sessionOptions] copy];
    [options setAnswerQualityEnabled:[sender isOn]];
    (void)[optionsDelegate updateSessionOptions:options
                                           changedFields:
                                             StrappySessionOptionAnswerQuality];
    [self setSessionOptions:[optionsDelegate sessionOptions]];
  }
  [sender setOn:[[self sessionOptions] answerQualityEnabled] animated:YES];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView
{
  (void)tableView;
  return kStrappyPromptOptionsSectionCount;
}

- (NSInteger)tableView:(UITableView *)tableView
 numberOfRowsInSection:(NSInteger)section
{
  (void)tableView;
  if (section == kStrappyPromptOptionsSectionAccounts) {
    return (NSInteger)[[self accounts] count];
  }
  if (section == kStrappyPromptOptionsSectionAssistantSet) {
    return (NSInteger)[[self assistantSets] count];
  }
  if (section == kStrappyPromptOptionsSectionModels) {
    return (NSInteger)[[self modelsForSelectedAccount] count];
  }
  if (section == kStrappyPromptOptionsSectionAvailableTools) {
    return [self supportsWebSearch] ? 2 : 1;
  }
  if (section == kStrappyPromptOptionsSectionLimits) {
    return kStrappyPromptOptionsLimitRowCount;
  }
  if (section == kStrappyPromptOptionsSectionSearchProvider) {
    return [self supportsSearchProvider] ?
      (NSInteger)[StrappyPromptSearchProviders() count] : 0;
  }
  return 0;
}

- (NSString *)tableView:(UITableView *)tableView
titleForHeaderInSection:(NSInteger)section
{
  (void)tableView;
  if (section == kStrappyPromptOptionsSectionAccounts) {
    return ([[self accounts] count] > 0U) ?
      NSLocalizedString(@"Account", nil) : nil;
  }
  if (section == kStrappyPromptOptionsSectionAssistantSet) {
    return ([[self assistantSets] count] > 0U)
      ? NSLocalizedString(@"Assistant", nil)
      : nil;
  }
  if (section == kStrappyPromptOptionsSectionModels) {
    return ([[self modelsForSelectedAccount] count] > 0U) ?
      NSLocalizedString(@"Model", nil) : nil;
  }
  if (section == kStrappyPromptOptionsSectionAvailableTools) {
    return NSLocalizedString(@"Tools", nil);
  }
  if (section == kStrappyPromptOptionsSectionLimits) {
    return NSLocalizedString(@"Limits", nil);
  }
  if (section == kStrappyPromptOptionsSectionSearchProvider) {
    return [self supportsSearchProvider] ?
      NSLocalizedString(@"Search Provider", nil) : nil;
  }
  return nil;
}

- (UITableViewCell *)tableView:(UITableView *)tableView
         cellForRowAtIndexPath:(NSIndexPath *)indexPath
{
  UITableViewCell *cell;

  if ([indexPath section] == kStrappyPromptOptionsSectionAccounts) {
    NSDictionary *account;
    NSString *identifier;
    NSString *name;
    NSString *providerIdentifier;
    BOOL enabled;

    cell = [tableView dequeueReusableCellWithIdentifier:@"AccountCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleSubtitle
       reuseIdentifier:@"AccountCell"];
      [[cell textLabel] setNumberOfLines:1];
      [[cell detailTextLabel] setNumberOfLines:1];
    }
    account = [[self accounts] objectAtIndex:(NSUInteger)[indexPath row]];
    identifier = StrappyMessageModelStringForRow(account, @"id");
    name = StrappyMessageModelStringForRow(account, @"name");
    providerIdentifier =
      StrappyMessageModelStringForRow(account, @"provider_id");
    enabled = StrappyPromptFirstUsableModelForProvider(
      [self modelsForAccountIdentifier:identifier], providerIdentifier) != nil;
    [[cell textLabel] setText:([name length] > 0U) ? name : identifier];
    if ([providerIdentifier isEqualToString:@"openrouter"]) {
      [[cell detailTextLabel] setText:@"OpenRouter"];
    } else if ([providerIdentifier isEqualToString:@"openai_chatgpt_official"]) {
      [[cell detailTextLabel] setText:@"ChatGPT — Official"];
    } else if ([providerIdentifier isEqualToString:@"openai_chatgpt"]) {
      [[cell detailTextLabel] setText:@"ChatGPT — Legacy"];
    } else {
      [[cell detailTextLabel] setText:NSLocalizedString(@"Custom", nil)];
    }
    [[cell textLabel] setTextColor:enabled ?
      [UIColor blackColor] : [UIColor grayColor]];
    [[cell detailTextLabel] setTextColor:[UIColor grayColor]];
    [cell setSelectionStyle:enabled ?
      UITableViewCellSelectionStyleBlue : UITableViewCellSelectionStyleNone];
    [cell setAccessoryView:nil];
    [cell setAccessoryType:
      [identifier isEqualToString:
        [[self sessionOptions] providerAccountIdentifier]]
        ? UITableViewCellAccessoryCheckmark
        : UITableViewCellAccessoryNone];
    return cell;
  }

  if ([indexPath section] == kStrappyPromptOptionsSectionAssistantSet) {
    NSDictionary *assistantSet;
    NSString *identifier;
    NSString *name;
    NSNumber *available;
    BOOL enabled;

    cell = [tableView dequeueReusableCellWithIdentifier:@"AssistantSetCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault
                                    reuseIdentifier:@"AssistantSetCell"];
      [[cell textLabel] setNumberOfLines:1];
    }
    assistantSet = [[self assistantSets]
      objectAtIndex:(NSUInteger)[indexPath row]];
    identifier = StrappyMessageModelStringForRow(assistantSet, @"id");
    name = StrappyMessageModelStringForRow(assistantSet, @"name");
    available = [assistantSet objectForKey:@"available"];
    enabled = [available isKindOfClass:[NSNumber class]] &&
      [available boolValue];
    [[cell textLabel] setText:([name length] > 0U) ? name : identifier];
    [[cell textLabel] setTextColor:enabled ?
      [UIColor blackColor] : [UIColor grayColor]];
    [cell setSelectionStyle:enabled ?
      UITableViewCellSelectionStyleBlue : UITableViewCellSelectionStyleNone];
    [cell setAccessoryType:
      [identifier isEqualToString:
        [[self sessionOptions] assistantSetIdentifier]]
        ? UITableViewCellAccessoryCheckmark
        : UITableViewCellAccessoryNone];
    return cell;
  }

  if ([indexPath section] == kStrappyPromptOptionsSectionAvailableTools) {
    NSDictionary *selectedModel;
    BOOL capabilityEnabled;
    BOOL webSearchRow;

    selectedModel = StrappyPromptSelectedModel([self models],
                                                [self sessionOptions]);
    webSearchRow = [self supportsWebSearch] && ([indexPath row] == 0);
    if (webSearchRow) {
      capabilityEnabled = StrappyPromptModelBoolean(selectedModel,
                                                     @"hosted_tools_enabled",
                                                     YES);
      cell = [tableView dequeueReusableCellWithIdentifier:@"WebSearchCell"];
      if (cell == nil) {
        cell = [[UITableViewCell alloc]
          initWithStyle:UITableViewCellStyleDefault
         reuseIdentifier:@"WebSearchCell"];
        [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
        [[cell textLabel] setNumberOfLines:1];
      }
      [[cell textLabel] setText:NSLocalizedString(@"Enable Web Search", nil)];
      [[cell textLabel] setTextColor:capabilityEnabled ?
        [UIColor blackColor] : [UIColor grayColor]];
      [[self webSearchSwitch]
        setOn:capabilityEnabled && [[self sessionOptions] webSearchEnabled]
      animated:NO];
      [[self webSearchSwitch] setEnabled:capabilityEnabled];
      [self bindAccessory:[self webSearchSwitch] toCell:cell];
      return cell;
    }

    cell = [tableView dequeueReusableCellWithIdentifier:@"BashCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleDefault
       reuseIdentifier:@"BashCell"];
      [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
      [[cell textLabel] setNumberOfLines:1];
    }
    [[cell textLabel] setText:NSLocalizedString(@"Enable Bash", nil)];
    capabilityEnabled = StrappyPromptModelBoolean(selectedModel,
                                                   @"local_functions_enabled",
                                                   YES);
    [[cell textLabel] setTextColor:capabilityEnabled ?
      [UIColor blackColor] : [UIColor grayColor]];
    [[self bashSwitch]
      setOn:capabilityEnabled && [[self sessionOptions] bashEnabled]
    animated:NO];
    [[self bashSwitch] setEnabled:capabilityEnabled];
    [self bindAccessory:[self bashSwitch] toCell:cell];
    return cell;
  }

  if (([indexPath section] == kStrappyPromptOptionsSectionLimits) &&
      ([indexPath row] ==
       kStrappyPromptOptionsLimitRowLimitToOneTool)) {
    cell = [tableView dequeueReusableCellWithIdentifier:@"LimitOneToolCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleDefault
       reuseIdentifier:@"LimitOneToolCell"];
      [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
      [[cell textLabel] setNumberOfLines:1];
    }
    [[cell textLabel] setText:NSLocalizedString(@"Limit to 1 Tool", nil)];
    [[cell textLabel] setTextColor:[UIColor blackColor]];
    [[self limitToOneToolSwitch]
      setOn:[[self sessionOptions] limitToOneTool]
    animated:NO];
    [cell setAccessoryType:UITableViewCellAccessoryNone];
    [self bindAccessory:[self limitToOneToolSwitch] toCell:cell];
    return cell;
  }

  if (([indexPath section] == kStrappyPromptOptionsSectionLimits) &&
      ([indexPath row] == kStrappyPromptOptionsLimitRowAnswerQuality)) {
    cell = [tableView dequeueReusableCellWithIdentifier:
      @"AnswerQualityCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleDefault
       reuseIdentifier:@"AnswerQualityCell"];
      [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
      [[cell textLabel] setNumberOfLines:1];
    }
    [[cell textLabel] setText:NSLocalizedString(
      @"Check Answer Quality", nil)];
    [[cell textLabel] setTextColor:[UIColor blackColor]];
    [[self answerQualitySwitch]
      setOn:[[self sessionOptions] answerQualityEnabled]
    animated:NO];
    [cell setAccessoryType:UITableViewCellAccessoryNone];
    [self bindAccessory:[self answerQualitySwitch] toCell:cell];
    return cell;
  }

  if ([indexPath section] == kStrappyPromptOptionsSectionLimits) {
    NSString *title;

    title = NSLocalizedString(@"Round Limit", nil);
    cell = [tableView dequeueReusableCellWithIdentifier:@"LimitValueCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleDefault
       reuseIdentifier:@"LimitValueCell"];
      [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
      [[cell textLabel] setNumberOfLines:1];
    }
    [[cell textLabel] setText:title];
    [[cell textLabel] setTextColor:[UIColor blackColor]];
    [[self roundLimitSlider] setAccessibilityLabel:title];
    [cell setAccessoryType:UITableViewCellAccessoryNone];
    [self bindAccessory:[self roundLimitControlView] toCell:cell];
    return cell;
  }

  if ([indexPath section] ==
      kStrappyPromptOptionsSectionSearchProvider) {
    NSString *webProvider;

    cell = [tableView dequeueReusableCellWithIdentifier:@"WebProviderCell"];
    if (cell == nil) {
      cell = [[UITableViewCell alloc]
        initWithStyle:UITableViewCellStyleDefault
       reuseIdentifier:@"WebProviderCell"];
      [[cell textLabel] setNumberOfLines:1];
    }
    webProvider = [StrappyPromptSearchProviders()
      objectAtIndex:(NSUInteger)[indexPath row]];
    [[cell textLabel] setText:StrappyPromptWebProviderTitle(webProvider)];
    if ([[self sessionOptions] webSearchEnabled] &&
        StrappyPromptModelBoolean(
          StrappyPromptSelectedModel([self models], [self sessionOptions]),
          @"hosted_tools_enabled", YES)) {
      [[cell textLabel] setTextColor:[UIColor blackColor]];
      [cell setSelectionStyle:UITableViewCellSelectionStyleBlue];
    } else {
      [[cell textLabel] setTextColor:[UIColor grayColor]];
      [cell setSelectionStyle:UITableViewCellSelectionStyleNone];
    }
    [cell setAccessoryView:nil];
    [cell setAccessoryType:
      [webProvider isEqualToString:[[self sessionOptions] webProvider]]
        ? UITableViewCellAccessoryCheckmark
        : UITableViewCellAccessoryNone];
    return cell;
  }

  cell = [tableView dequeueReusableCellWithIdentifier:@"ModelCell"];
  if (cell == nil) {
    cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle
                                  reuseIdentifier:@"ModelCell"];
    [[cell textLabel] setNumberOfLines:1];
    [[cell detailTextLabel] setNumberOfLines:1];
  }

  {
    NSArray *models;
    NSDictionary *model;
    NSString *identifier;

    models = [self modelsForSelectedAccount];
    model = [models objectAtIndex:(NSUInteger)[indexPath row]];
    identifier = StrappyMessageModelStringForRow(model, @"id");
    [[cell textLabel] setText:StrappyMessageModelDisplayNameForRow(model)];
    [[cell detailTextLabel] setText:StrappyModelCellDetailText(model)];
    [[cell textLabel] setTextColor:StrappyPromptModelIsUsable(model) ?
      [UIColor blackColor] : [UIColor grayColor]];
    [[cell detailTextLabel] setTextColor:[UIColor grayColor]];
    [cell setSelectionStyle:StrappyPromptModelIsUsable(model) ?
      UITableViewCellSelectionStyleBlue : UITableViewCellSelectionStyleNone];
    [cell setAccessoryView:nil];
    [cell setAccessoryType:
      [identifier isEqualToString:[[self sessionOptions] modelIdentifier]]
        ? UITableViewCellAccessoryCheckmark
        : UITableViewCellAccessoryNone];
  }
  return cell;
}

- (NSIndexPath *)tableView:(UITableView *)tableView
  willSelectRowAtIndexPath:(NSIndexPath *)indexPath
{
  (void)tableView;
  if ([indexPath section] == kStrappyPromptOptionsSectionAccounts) {
    NSDictionary *account;
    NSString *providerIdentifier;

    if ((NSUInteger)[indexPath row] >= [[self accounts] count]) {
      return nil;
    }
    account = [[self accounts] objectAtIndex:(NSUInteger)[indexPath row]];
    providerIdentifier =
      StrappyMessageModelStringForRow(account, @"provider_id");
    return (StrappyPromptFirstUsableModelForProvider(
      [self modelsForAccountIdentifier:
        StrappyMessageModelStringForRow(account, @"id")],
      providerIdentifier) != nil) ? indexPath : nil;
  }
  if ([indexPath section] == kStrappyPromptOptionsSectionAssistantSet) {
    NSDictionary *assistantSet;
    NSNumber *available;

    if ((NSUInteger)[indexPath row] >= [[self assistantSets] count]) {
      return nil;
    }
    assistantSet = [[self assistantSets]
      objectAtIndex:(NSUInteger)[indexPath row]];
    available = [assistantSet objectForKey:@"available"];
    return ([available isKindOfClass:[NSNumber class]] &&
            [available boolValue]) ? indexPath : nil;
  }
  if ([indexPath section] ==
      kStrappyPromptOptionsSectionSearchProvider) {
    if (![self supportsSearchProvider] ||
        ![[self sessionOptions] webSearchEnabled] ||
        !StrappyPromptModelBoolean(
          StrappyPromptSelectedModel([self models], [self sessionOptions]),
          @"hosted_tools_enabled",
          YES)) {
      return nil;
    }
    return ((NSUInteger)[indexPath row] <
      [StrappyPromptSearchProviders() count]) ? indexPath : nil;
  }
  if (([indexPath section] == kStrappyPromptOptionsSectionAvailableTools) ||
      ([indexPath section] == kStrappyPromptOptionsSectionLimits)) {
    return nil;
  }
  if ([indexPath section] != kStrappyPromptOptionsSectionModels) {
    return nil;
  }
  if ((NSUInteger)[indexPath row] >=
      [[self modelsForSelectedAccount] count]) {
    return nil;
  }
  return StrappyPromptModelIsUsable(
    [[self modelsForSelectedAccount]
      objectAtIndex:(NSUInteger)[indexPath row]]) ?
      indexPath : nil;
}

- (void)tableView:(UITableView *)tableView
didSelectRowAtIndexPath:(NSIndexPath *)indexPath
{
  NSDictionary *model;
  NSString *modelIdentifier;

  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  if ([indexPath section] == kStrappyPromptOptionsSectionAccounts) {
    NSDictionary *account;
    NSDictionary *firstModel;
    NSString *accountIdentifier;
    NSString *providerIdentifier;
    StrappySessionOptionMask changedFields;
    StrappySessionOptions *options;

    if ((NSUInteger)[indexPath row] >= [[self accounts] count]) {
      return;
    }
    account = [[self accounts] objectAtIndex:(NSUInteger)[indexPath row]];
    accountIdentifier = StrappyMessageModelStringForRow(account, @"id");
    providerIdentifier =
      StrappyMessageModelStringForRow(account, @"provider_id");
    firstModel = StrappyPromptFirstUsableModelForProvider(
      [self modelsForAccountIdentifier:accountIdentifier], providerIdentifier);
    if (([accountIdentifier length] == 0U) || (firstModel == nil)) {
      return;
    }
    options = [[[self optionsDelegate] sessionOptions] copy];
    [options setProviderAccountIdentifier:accountIdentifier];
    [options setModelIdentifier:
      StrappyMessageModelStringForRow(firstModel, @"id")];
    changedFields = StrappySessionOptionProviderAccount |
      StrappySessionOptionModel;
    if ([providerIdentifier isEqualToString:@"openai_chatgpt"] ||
        [providerIdentifier isEqualToString:@"openai_chatgpt_official"]) {
      [options setWebProvider:StrappyWebProviderNative];
      changedFields |= StrappySessionOptionWebProvider;
    } else if ([providerIdentifier isEqualToString:@"other"]) {
      [options setWebSearchEnabled:NO];
      [options setWebProvider:StrappyWebProviderNone];
      changedFields |= StrappySessionOptionWebSearch |
        StrappySessionOptionWebProvider;
    } else if ([[options webProvider]
                 isEqualToString:StrappyWebProviderNone]) {
      [options setWebProvider:StrappyWebProviderAuto];
      changedFields |= StrappySessionOptionWebProvider;
    }
    (void)[[self optionsDelegate] updateSessionOptions:options
                                         changedFields:changedFields];
    [self refreshOptionValues];
    return;
  }
  if ([indexPath section] ==
      kStrappyPromptOptionsSectionSearchProvider) {
    NSString *webProvider;
    StrappySessionOptions *options;

    if ((NSUInteger)[indexPath row] >=
        [StrappyPromptSearchProviders() count]) {
      return;
    }
    webProvider = [StrappyPromptSearchProviders()
      objectAtIndex:(NSUInteger)[indexPath row]];
    options = [[[self optionsDelegate] sessionOptions] copy];
    [options setWebProvider:webProvider];
    if ([[self optionsDelegate] updateSessionOptions:options
                                                changedFields:
                                                  StrappySessionOptionWebProvider]) {
      [self setSessionOptions:
        [[self optionsDelegate] sessionOptions]];
      [self refreshCollection];
    } else {
      [self refreshOptionValues];
    }
    return;
  }
  if ([indexPath section] == kStrappyPromptOptionsSectionAssistantSet) {
    NSDictionary *assistantSet;
    NSString *assistantSetIdentifier;
    StrappySessionOptions *options;

    if ((NSUInteger)[indexPath row] >= [[self assistantSets] count]) {
      return;
    }
    assistantSet = [[self assistantSets]
      objectAtIndex:(NSUInteger)[indexPath row]];
    assistantSetIdentifier =
      StrappyMessageModelStringForRow(assistantSet, @"id");
    if ([assistantSetIdentifier length] == 0U) {
      return;
    }
    options = [[[self optionsDelegate] sessionOptions] copy];
    [options setAssistantSetIdentifier:assistantSetIdentifier];
    (void)[[self optionsDelegate]
      updateSessionOptions:options
             changedFields:StrappySessionOptionAssistantSet];
    [self refreshOptionValues];
    return;
  }
  if (([indexPath section] != kStrappyPromptOptionsSectionModels) ||
      ([[self modelsForSelectedAccount] count] == 0U)) {
    return;
  }

  model = [[self modelsForSelectedAccount]
    objectAtIndex:(NSUInteger)[indexPath row]];
  modelIdentifier = StrappyMessageModelStringForRow(model, @"id");
  if ([modelIdentifier length] == 0U) {
    return;
  }

  {
    StrappySessionOptionMask changedFields;
    StrappySessionOptions *options;

    options = [[[self optionsDelegate] sessionOptions] copy];
    [options setModelIdentifier:modelIdentifier];
    changedFields = StrappySessionOptionModel;
    if ([[options providerAccountIdentifier] length] > 0U) {
      changedFields |= StrappySessionOptionProviderAccount;
    }
    (void)[[self optionsDelegate]
      updateSessionOptions:options changedFields:changedFields];
    [self refreshOptionValues];
  }
}

- (void)dealloc
{
  [[NSNotificationCenter defaultCenter] removeObserver:self];
}

@end
